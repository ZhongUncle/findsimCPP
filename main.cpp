// SPDX-FileCopyrightText: 2026 ZhongUncle
// SPDX-License-Identifier: Apache-2.0
#include <Accelerate/Accelerate.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <map>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <webp/decode.h>

namespace fs = std::filesystem;

static std::string lowercase_extension(const fs::path &path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return ext;
}

// ==========================================
// 1. 图像处理核心组件
// ==========================================
class ImageProcessor {
public:
    static const int TARGET_GRID = 16;
    static const int VEC_SIZE = TARGET_GRID * TARGET_GRID * 3;

    static std::vector<float> compute_feature(const fs::path &path) {
        const auto ext = lowercase_extension(path);
        std::vector<float> vec;
        if (ext == ".arw") {
            vec = downsample_imageio(path, true);
            if (vec.empty()) return {};
        } else {
            int w = 0, h = 0, n = 0;
            unsigned char *data = nullptr;
            if (ext == ".webp") {
                std::ifstream file(path, std::ios::binary | std::ios::ate);
                if (!file.is_open())
                    return {};
                auto size = file.tellg();
                if (size <= 0)
                    return {};
                file.seekg(0);
                std::vector<unsigned char> buffer(size);
                if (!file.read((char *)buffer.data(), size))
                    return {};
                data = WebPDecodeRGB(buffer.data(), size, &w, &h);
            } else {
                data = stbi_load(path.c_str(), &w, &h, &n, 3);
            }
            if (!data) {
                // 扩展名可能与实际编码不符，由 ImageIO 识别文件内容。
                vec = downsample_imageio(path, false);
                if (vec.empty()) return {};
            } else {
                vec = downsample(data, w, h, 384, 384);
                if (ext == ".webp")
                    WebPFree(data);
                else
                    stbi_image_free(data);
            }
        }

        vec = downsample(vec, 384, 384, 128, 128);
        vec = downsample(vec, 128, 128, 64, 64);
        vec = downsample(vec, 64, 64, TARGET_GRID, TARGET_GRID);
        return vec;
    }

private:
    static std::vector<float> downsample_imageio(const fs::path &path, bool require_arw) {
        const auto &name = path.native();
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(
            nullptr, reinterpret_cast<const UInt8 *>(name.data()), name.size(), false);
        if (!url) return {};
        CGImageSourceRef source = CGImageSourceCreateWithURL(url, nullptr);
        CFRelease(url);
        if (!source) return {};
        CFStringRef type = CGImageSourceGetType(source);
        if (!type || (require_arw && !CFEqual(type, CFSTR("com.sony.arw-raw-image")))) {
            CFRelease(source);
            return {};
        }

        int orientation = 1;
        CFDictionaryRef properties = CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr);
        if (properties) {
            const auto value = CFDictionaryGetValue(properties, kCGImagePropertyOrientation);
            if (value && CFGetTypeID(value) == CFNumberGetTypeID())
                CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberIntType, &orientation);
            CFRelease(properties);
        }

        const void *keys[] = {kCGImageSourceShouldCacheImmediately};
        const void *values[] = {kCFBooleanTrue};
        CFDictionaryRef options =
            CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks,
                               &kCFTypeDictionaryValueCallBacks);
        CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, options);
        CFRelease(options);
        CFRelease(source);
        if (!image) return {};

        constexpr int grid = 384;
        constexpr int channels = 4;
        CGColorSpaceRef color_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef context =
            CGBitmapContextCreate(nullptr, grid, grid, 8, grid * channels, color_space,
                                  kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(color_space);
        if (!context) {
            CGImageRelease(image);
            return {};
        }

        // EXIF 方向在以图像中心为原点的坐标系中应用。
        const CGAffineTransform transforms[] = {
            CGAffineTransformIdentity,
            CGAffineTransformMake(-1, 0, 0, 1, 0, 0),
            CGAffineTransformMake(-1, 0, 0, -1, 0, 0),
            CGAffineTransformMake(1, 0, 0, -1, 0, 0),
            CGAffineTransformMake(0, -1, -1, 0, 0, 0),
            CGAffineTransformMake(0, -1, 1, 0, 0, 0),
            CGAffineTransformMake(0, 1, 1, 0, 0, 0),
            CGAffineTransformMake(0, 1, -1, 0, 0, 0),
        };
        CGContextTranslateCTM(context, grid / 2.0, grid / 2.0);
        if (orientation >= 1 && orientation <= 8)
            CGContextConcatCTM(context, transforms[orientation - 1]);
        CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
        CGContextDrawImage(context, CGRectMake(-grid / 2.0, -grid / 2.0, grid, grid), image);
        CGImageRelease(image);
        const auto *data = static_cast<const unsigned char *>(CGBitmapContextGetData(context));
        auto vec = downsample(data, grid, grid, grid, grid, channels);
        CGContextRelease(context);
        if (std::none_of(vec.begin(), vec.end(), [](float value) { return value > 0; })) return {};
        return vec;
    }

    static std::vector<float> downsample(const unsigned char *src, int old_w, int old_h, int new_w,
                                         int new_h, int channels = 3) {
        std::vector<float> dst(new_w * new_h * 3, 0.0f);
        float scale_x = (float)old_w / new_w; float scale_y = (float)old_h / new_h;
        for (int i = 0; i < new_h; ++i) {
            for (int j = 0; j < new_w; ++j) {
                int x1 = (int)(j * scale_x), x2 = (int)((j + 1) * scale_x);
                int y1 = (int)(i * scale_y), y2 = (int)((i + 1) * scale_y);
                float r = 0, g = 0, b = 0; int count = 0;
                for (int y = y1; y < std::max(y1 + 1, std::min(y2, old_h)); ++y) {
                    for (int x = x1; x < std::max(x1 + 1, std::min(x2, old_w)); ++x) {
                        int idx = (y * old_w + x) * channels;
                        r += src[idx] / 255.0f; g += src[idx+1] / 255.0f; b += src[idx+2] / 255.0f;
                        count++;
                    }
                }
                int dst_idx = (i * new_w + j) * 3;
                dst[dst_idx] = r / count; dst[dst_idx+1] = g / count; dst[dst_idx+2] = b / count;
            }
        }
        return dst;
    }

    static std::vector<float> downsample(const std::vector<float>& src, int old_w, int old_h, int new_w, int new_h) {
        std::vector<float> dst(new_w * new_h * 3, 0.0f);
        float scale_x = (float)old_w / new_w; float scale_y = (float)old_h / new_h;
        for (int i = 0; i < new_h; ++i) {
            for (int j = 0; j < new_w; ++j) {
                int x1 = (int)(j * scale_x), x2 = (int)((j + 1) * scale_x);
                int y1 = (int)(i * scale_y), y2 = (int)((i + 1) * scale_y);
                float r = 0, g = 0, b = 0; int count = 0;
                for (int y = y1; y < std::max(y1 + 1, std::min(y2, old_h)); ++y) {
                    for (int x = x1; x < std::max(x1 + 1, std::min(x2, old_w)); ++x) {
                        int idx = (y * old_w + x) * 3;
                        r += src[idx]; g += src[idx+1]; b += src[idx+2];
                        count++;
                    }
                }
                int dst_idx = (i * new_w + j) * 3;
                dst[dst_idx] = r / count; dst[dst_idx+1] = g / count; dst[dst_idx+2] = b / count;
            }
        }
        return dst;
    }
};

// ==========================================
// 2. 数据库管理组件
// ==========================================
using FileStamp = std::array<uint64_t, 7>;

static bool file_stamp(const fs::path &path, FileStamp &stamp) {
    struct stat info{};
    if (lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
        return false;
    stamp = {uint64_t(info.st_dev),
             uint64_t(info.st_ino),
             uint64_t(info.st_size),
             uint64_t(info.st_mtimespec.tv_sec),
             uint64_t(info.st_mtimespec.tv_nsec),
             uint64_t(info.st_ctimespec.tv_sec),
             uint64_t(info.st_ctimespec.tv_nsec)};
    return true;
}

class DatabaseManager {
    // 旧程序会把开头的零读作空库，避免误读新格式。
    static constexpr char HEADER[] = {'\0', '\0', '\0', '\0', 'F', 'S', 'V', '2'};
    std::map<std::string, std::vector<float>> data_;
    std::map<std::string, FileStamp> stamps_;
    fs::path db_path_;

    static void update_hash(uint64_t &hash, const void *data, size_t size) {
        auto bytes = static_cast<const unsigned char *>(data);
        for (size_t i = 0; i < size; ++i) {
            hash ^= bytes[i];
            hash *= 1099511628211ULL;
        }
    }

    bool read_records(FILE *in) {
        uint64_t hash = 14695981039346656037ULL;
        auto read = [&](void *ptr, size_t size) {
            if (fread(ptr, 1, size, in) != size)
                return false;
            update_hash(hash, ptr, size);
            return true;
        };
        char header[sizeof HEADER];
        uint32_t count;
        if (!read(header, sizeof header) || memcmp(header, HEADER, sizeof header) ||
            !read(&count, sizeof count))
            return false;
        for (uint32_t i = 0; i < count; ++i) {
            uint16_t len;
            if (!read(&len, sizeof len) || !len || len > NAME_MAX)
                return false;
            std::string name(len, ' ');
            FileStamp stamp;
            std::vector<float> vec(ImageProcessor::VEC_SIZE);
            if (!read(name.data(), len) || name.find('/') != std::string::npos ||
                name.find('\0') != std::string::npos || name == "." || name == ".." ||
                contains(name) || !read(stamp.data(), sizeof stamp) ||
                !read(vec.data(), vec.size() * sizeof(float)))
                return false;
            for (float x : vec)
                if (!std::isfinite(x) || x < 0 || x > 1)
                    return false;
            add(name, vec, stamp);
        }
        uint64_t stored;
        return fread(&stored, 1, sizeof stored, in) == sizeof stored && stored == hash &&
               fgetc(in) == EOF && !ferror(in);
    }

  public:
    explicit DatabaseManager(const fs::path &path) : db_path_(path) {}
    enum class Status { Missing, Loaded, Rebuild, Error };
    Status load() {
        struct stat info{};
        if (lstat(db_path_.c_str(), &info) != 0)
            return errno == ENOENT ? Status::Missing : Status::Error;
        if (!S_ISREG(info.st_mode))
            return Status::Error;
        int fd = open(db_path_.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0)
            return Status::Error;
        FILE *in = fdopen(fd, "rb");
        if (!in) {
            close(fd);
            return Status::Error;
        }
        bool ok = read_records(in);
        bool failed = ferror(in);
        if (fclose(in) != 0 || failed)
            return Status::Error;
        if (ok)
            return Status::Loaded;
        data_.clear();
        stamps_.clear();
        return Status::Rebuild;
    }

    bool save() const {
        std::string tmp = db_path_.string() + ".XXXXXX";
        int fd = mkstemp(tmp.data());
        if (fd < 0)
            return false;
        FILE *out = fdopen(fd, "wb");
        if (!out) {
            close(fd);
            unlink(tmp.c_str());
            return false;
        }
        uint64_t hash = 14695981039346656037ULL;
        auto write = [&](const void *ptr, size_t size) {
            update_hash(hash, ptr, size);
            return fwrite(ptr, 1, size, out) == size;
        };
        uint32_t count = data_.size();
        bool ok = write(HEADER, sizeof HEADER) && write(&count, sizeof count);
        for (const auto &[name, vec] : data_) {
            uint16_t len = name.size();
            const auto &stamp = stamps_.at(name);
            ok = ok && write(&len, sizeof len) && write(name.data(), len) &&
                 write(stamp.data(), sizeof stamp) && write(vec.data(), vec.size() * sizeof(float));
            if (!ok)
                break;
        }
        ok = ok && fwrite(&hash, 1, sizeof hash, out) == sizeof hash;
        if (fclose(out) != 0)
            ok = false;
        if (ok && rename(tmp.c_str(), db_path_.c_str()) == 0)
            return true;
        unlink(tmp.c_str());
        return false;
    }

    const auto &get_all() const { return data_; }
    void add(const std::string &name, const std::vector<float> &vec, const FileStamp &stamp) {
        data_[name] = vec;
        stamps_[name] = stamp;
    }
    void remove(const std::string &name) {
        data_.erase(name);
        stamps_.erase(name);
    }
    bool contains(const std::string &name) const { return data_.count(name); }
    bool matches(const std::string &name, const FileStamp &stamp) const {
        return contains(name) && stamps_.at(name) == stamp;
    }
};

// ==========================================
// 3. 比对引擎组件
// ==========================================
class DuplicateEngine {
  private:
    struct UnionFind {
        std::vector<int> parent;
        UnionFind(int n) {
            parent.resize(n);
            for (int i = 0; i < n; ++i)
                parent[i] = i;
        }
        int find(int i) {
            if (parent[i] == i)
                return i;
            return parent[i] = find(parent[i]);
        }
        void unite(int i, int j) {
            int root_i = find(i);
            int root_j = find(j);
            if (root_i != root_j)
                parent[root_i] = root_j;
        }
    };

  public:
    static std::vector<std::vector<int>>
    find_duplicates(const std::vector<std::pair<std::string, std::vector<float>>> &items) {
        size_t n = items.size();
        std::mutex match_mtx;
        std::vector<std::pair<int, int>> matches;
        unsigned int num_threads = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::future<void>> futures;
        size_t chunk_size = (n + num_threads - 1) / num_threads;
        constexpr double THRESHOLD = 0.999;
        constexpr double ARW_THRESHOLD = 0.9995;
        std::vector<bool> is_arw(n);
        std::vector<float> norms(n);
        for (size_t i = 0; i < n; ++i) {
            is_arw[i] = lowercase_extension(items[i].first) == ".arw";
            vDSP_svesq(items[i].second.data(), 1, &norms[i], ImageProcessor::VEC_SIZE);
        }

        for (size_t start_i = 0; start_i < n; start_i += chunk_size) {
            size_t end_i = std::min(start_i + chunk_size, n);
            futures.push_back(std::async(std::launch::async, [&, start_i, end_i]() {
                for (size_t i = start_i; i < end_i; ++i) {
                    for (size_t j = i + 1; j < n; ++j) {
                        float dot;
                        vDSP_dotpr(items[i].second.data(), 1, items[j].second.data(), 1, &dot,
                                   ImageProcessor::VEC_SIZE);
                        float sim = dot / (std::sqrt(norms[i] * norms[j]) + 1e-9f);
                        if (sim >= (is_arw[i] && is_arw[j] ? ARW_THRESHOLD : THRESHOLD)) {
                            std::lock_guard<std::mutex> lock(match_mtx);
                            matches.push_back({(int)i, (int)j});
                        }
                    }
                }
            }));
        }
        for (auto &f : futures)
            f.get();

        UnionFind uf((int)n);
        for (auto &pair : matches)
            uf.unite(pair.first, pair.second);

        std::map<int, std::vector<int>> groups_map;
        for (int i = 0; i < (int)n; ++i)
            groups_map[uf.find(i)].push_back(i);

        std::vector<std::vector<int>> result;
        for (auto const &[root, members] : groups_map)
            if (members.size() > 1)
                result.push_back(members);
        return result;
    }
};

// ==========================================
// 4. 主流程逻辑
// ==========================================
int main(int argc, char *argv[]) {
    // 1. 初始化
    std::string dir_path_str = ".";
    bool zh = false, dry_run = false, help = false, version = false;
    bool have_dir = false, have_lang = false, invalid = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-i" && !have_dir && i + 1 < argc && argv[i + 1][0] && argv[i + 1][0] != '-') {
            dir_path_str = argv[++i];
            have_dir = true;
        } else if (arg == "--lang" && !have_lang && i + 1 < argc) {
            std::string lang = argv[++i];
            have_lang = true;
            zh = lang == "zh";
            if (!zh && lang != "en")
                invalid = true;
        } else if (arg == "--dry-run")
            dry_run = true;
        else if (arg == "-h" || arg == "--help")
            help = true;
        else if (arg == "--version")
            version = true;
        else
            invalid = true;
    }
    auto tr = [zh](const char *en, const char *cn) { return zh ? cn : en; };
    if (invalid) {
        std::cerr << tr("Invalid arguments. See findsim --help.\n",
                        "参数无效，请查看 findsim --help。\n");
        return 2;
    }
    if (help) {
        std::cout << tr("Usage: ", "用法: ")
                  << "findsim [-i DIR] [--lang en|zh] [--dry-run] [-h|--help] [--version]\n"
                  << tr("Scan one directory (default: current). Review groups before permanent "
                        "deletion.\n",
                        "扫描单个目录（默认当前目录）。永久删除前请核对分组。\n")
                  << tr("--dry-run  Preview without writing the cache or deleting files.\n",
                        "--dry-run  仅预览，不写缓存、不删除文件。\n");
        return 0;
    }
    if (version) {
        std::cout << "findsim " << FINDSIM_VERSION << "\n"
                  << "findsimCPP by ZhongUncle | https://github.com/ZhongUncle/findsimCPP\n"
                  << "Source ID: urn:uuid:f883d68e-31cb-4a08-a477-2bc4f01b64dc\n"
                  << "License: Apache-2.0\n";
        return 0;
    }
    if (dry_run)
        std::cout << tr("Dry run. No files will be changed.\n", "仅预览，不修改任何文件。\n");

    auto display = [](const std::string &name) {
        std::string result = "\"";
        constexpr char HEX[] = "0123456789ABCDEF";
        for (unsigned char c : name) {
            if (c < 32 || c == 127) {
                result += "\\x";
                result += HEX[c >> 4];
                result += HEX[c & 15];
            } else {
                if (c == '\\' || c == '"')
                    result += '\\';
                result += c;
            }
        }
        return result + '"';
    };
    std::error_code dir_error;
    fs::path dir_path = fs::absolute(fs::path(dir_path_str), dir_error);
    if (dir_error || !fs::is_directory(dir_path, dir_error)) {
        std::cerr << tr("Directory missing or inaccessible.\n", "❌ 目录不存在\n");
        return 1;
    }

    DatabaseManager db(dir_path / ".vectors.db");
    auto status = db.load();
    if (status == DatabaseManager::Status::Error) {
        std::cerr << tr("Cannot safely read .vectors.db. Stopping.\n",
                        "无法安全读取 .vectors.db，已停止。\n");
        return 1;
    }
    if (status == DatabaseManager::Status::Rebuild)
        std::cerr << tr("Legacy or invalid cache. Recomputing features.\n",
                        "旧版或损坏的缓存，将重新计算。\n");
    if (status == DatabaseManager::Status::Loaded)
        std::cout << tr("Cached records loaded: ", "✅ 加载完成，共 ") << db.get_all().size()
                  << tr("\n", " 条记录。\n");
    auto save_cache = [&]() {
        if (dry_run || db.save())
            return true;
        std::cerr << tr("Could not save .vectors.db.\n", "无法保存 .vectors.db。\n");
        return false;
    };

    std::map<std::string, FileStamp> files;
    std::vector<fs::path> pending;
    std::error_code scan_error;
    for (fs::directory_iterator it(dir_path, scan_error), end; !scan_error && it != end;
         it.increment(scan_error)) {
        auto path = it->path();
        const auto ext = lowercase_extension(path);
        if (ext != ".jpg" && ext != ".jpeg" && ext != ".png" && ext != ".webp" && ext != ".arw")
            continue;
        auto name = path.filename().string();
        FileStamp stamp;
        if (!file_stamp(path, stamp)) {
            std::cerr << tr("Skipping unreadable or non-regular file: ",
                            "跳过无法读取的文件或非普通文件: ")
                      << display(name) << "\n";
            continue;
        }
        files.emplace(name, stamp);
        if (!db.matches(name, stamp))
            pending.push_back(path);
    }
    if (scan_error) {
        std::cerr << tr("Cannot scan directory.\n", "无法扫描目录。\n");
        return 1;
    }
    std::vector<std::string> to_remove;
    for (const auto &[name, vec] : db.get_all()) {
        auto it = files.find(name);
        if (it == files.end() || !db.matches(name, it->second))
            to_remove.push_back(name);
    }
    for (const auto &name : to_remove)
        db.remove(name);
    if (!to_remove.empty())
        std::cout << tr("Stale records ignored: ", "🧹 清理了 ") << to_remove.size()
                  << tr("\n", " 条记录。\n");

    int newly_computed = 0;
    bool updated = !to_remove.empty() || status == DatabaseManager::Status::Rebuild;
    bool save_failed = false;

    if (!pending.empty()) {
        const size_t T = std::max(1u, std::thread::hardware_concurrency());
        std::atomic<size_t> next_idx{0};
        std::atomic<int> done_workers{0};
        std::mutex results_mtx;
        std::vector<std::pair<std::string, std::vector<float>>> results;

        // T 个常驻 worker:抢一张 → 解码 → 推结果
        std::vector<std::thread> workers;
        workers.reserve(T);
        for (size_t t = 0; t < T; ++t) {
            workers.emplace_back([&]() {
                while (true) {
                    size_t i = next_idx.fetch_add(1);
                    if (i >= pending.size())
                        break;
                    auto feat = ImageProcessor::compute_feature(pending[i]);
                    std::string name = pending[i].filename().string();
                    std::lock_guard<std::mutex> lock(results_mtx);
                    results.emplace_back(std::move(name), std::move(feat));
                }
                done_workers.fetch_add(1);
            });
        }

        // 主线程:边收边 add / save,与 baseline 相同的每 100 张 save 语义
        while (true) {
            const bool all_done = done_workers.load() == static_cast<int>(T);
            std::vector<std::pair<std::string, std::vector<float>>> batch;
            {
                std::lock_guard<std::mutex> lock(results_mtx);
                std::swap(batch, results);
            }
            for (auto &[name, vec] : batch) {
                if (vec.empty()) {
                    std::cerr << tr("Cannot decode, skipping: ", "⚠️ 无法解码，已跳过: ")
                              << display(name) << '\n';
                    continue;
                }
                FileStamp stamp;
                if (!file_stamp(dir_path / name, stamp) || stamp != files.at(name)) {
                    std::cerr << tr("File changed, skipping: ", "文件已变化，跳过: ")
                              << display(name) << "\n";
                    continue;
                }
                db.add(name, vec, stamp);
                updated = true;
                newly_computed++;
                if (newly_computed % 100 == 0) {
                    std::cout << tr("Images processed: ", "   [新图处理] 已处理 ") << newly_computed
                              << tr("", " 张") << std::endl;
                    if (!save_failed && !save_cache())
                        save_failed = true;
                }
            }
            // 观察到所有线程完成后，再取走最后一批结果。
            if (all_done)
                break;
            if (batch.empty())
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        for (auto &w : workers)
            w.join();
    }

    if (save_failed)
        return 1;
    if (updated) {
        if (!save_cache())
            return 1;
        if (newly_computed > 0)
            std::cout << tr("Features computed: ", "✅ 处理完毕，新增 ") << newly_computed
                      << tr("\n", " 条。\n");
    }

    // 4. 比对逻辑
    auto &db_data = db.get_all();
    if (db_data.size() < 2) {
        std::cout << tr("Fewer than two images.\n", "✅ 图片不足\n");
        return 0;
    }

    std::vector<std::pair<std::string, std::vector<float>>> items(db_data.begin(), db_data.end());
    auto dup_groups = DuplicateEngine::find_duplicates(items);

    if (dup_groups.empty()) {
        std::cout << tr("No similar images found.\n", "✅ 未找到重复文件\n");
        return 0;
    }

    // 排序与展示
    std::vector<uintmax_t> sizes(items.size());
    for (auto &g : dup_groups) {
        for (int i : g) {
            std::error_code ec;
            sizes[i] = fs::file_size(dir_path / items[i].first, ec);
            if (ec) {
                std::cerr << tr("Cannot read file size, cancelling: ",
                                "无法读取文件大小，取消清理: ")
                          << display(items[i].first) << "\n";
                return 1;
            }
        }
        std::sort(g.begin(), g.end(), [&](int a, int b) {
            return sizes[a] != sizes[b] ? sizes[a] > sizes[b] : items[a].first < items[b].first;
        });
    }

    std::cout << tr("\nSimilar groups: ", "\n⚠️ 发现 ") << dup_groups.size()
              << tr("\n", " 组重复。\n");
    for (int idx = 0; idx < (int)dup_groups.size(); ++idx) {
        const auto &g = dup_groups[idx];
        std::cout << "[" << idx + 1 << tr("] Keep: ", "] 保留: ") << display(items[g[0]].first);
        for (size_t k = 1; k < g.size(); ++k)
            std::cout << tr(" | Delete: ", " | 删除: ") << display(items[g[k]].first);
        std::cout << "\n";
    }

    if (dry_run)
        return 0;
    std::cout << tr("\nPermanently remove all files marked for deletion? (y/N): ",
                    "\n永久删除以上标为删除的所有文件？(y/N): ");
    std::string confirm;
    std::getline(std::cin, confirm);
    if (confirm == "y" || confirm == "yes") {
        // 先检查整份清单，包括每组要保留的文件。
        auto unchanged = [&](int i) {
            FileStamp stamp;
            const auto &name = items[i].first;
            return file_stamp(dir_path / name, stamp) && db.matches(name, stamp);
        };
        for (const auto &g : dup_groups) {
            for (int i : g) {
                if (!unchanged(i) ||
                    ImageProcessor::compute_feature(dir_path / items[i].first) != items[i].second ||
                    !unchanged(i)) {
                    std::cerr << tr("File changed or unverifiable, cancelling: ",
                                    "文件已变化或无法验证，取消清理: ")
                              << display(items[i].first) << "\n";
                    return 1;
                }
            }
        }
        bool failed = false;
        for (const auto &g : dup_groups) {
            for (size_t k = 1; k < g.size(); ++k) {
                const auto &name = items[g[k]].first;
                std::error_code ec;
                if (!unchanged(g[0]) || !unchanged(g[k]) || !fs::remove(dir_path / name, ec)) {
                    std::cerr << tr("File changed or removal failed, stopping: ",
                                    "文件变化或删除失败，已停止: ")
                              << display(name) << "\n";
                    failed = true;
                    break;
                }
                db.remove(name);
            }
            if (failed)
                break;
        }
        if (!save_cache() || failed)
            return 1;
        std::cout << tr("Cleanup complete.\n", "✅ 清理完成。\n");
    }
    return 0;
}
