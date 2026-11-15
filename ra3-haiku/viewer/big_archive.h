#ifndef BIG_ARCHIVE_H
#define BIG_ARCHIVE_H

/*! @file big_archive.h
 * Finds and reads files inside the game's .big archives, where Zero Hour keeps its textures.
 *
 * Core: big_index_t, filled with big_index_add_dir(), and big_read() to get one file's bytes by
 * its name alone.
 * Detail: an archive starts with "BIGF", its size, the count of its files and the offset of the
 * first one, the last two big-endian; then, for each file, its offset and size (big-endian) and
 * its path, ended by a zero. The index knows a file by its name without the folders and in lower
 * case, because the game names a texture that way and the archives do not agree on the case; of
 * two files of one name the first one added stays.
 * @date 14-11-2026 */

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

/*! Where one file lies: the archive that holds it, and its place and size in there.
 * @date 14-11-2026 */
struct big_entry_t {
    std::string archive;
    uint32_t offset = 0;
    uint32_t size = 0;
};

/*! The files of the archives added so far, by name. @date 14-11-2026 */
struct big_index_t {
    std::map<std::string, big_entry_t> by_name;
};

/*! Adds the files of one archive to the index and answers how many it holds, or -1 when the
 * path is not a readable .big archive. @date 14-11-2026 */
inline int big_index_add(big_index_t &index, const std::string &archive_path);

/*! Adds the files of every .big archive that lies directly in the folder, in the order of the
 * archives' names, and answers how many archives it read. @date 14-11-2026 */
inline int big_index_add_dir(big_index_t &index, const std::string &dir);

/*! Reads the file of that name into bytes. It answers false when the index has no such file or
 * the archive cannot be read any more. @date 14-11-2026 */
inline bool big_read(const big_index_t &index, const std::string &file_name,
        std::vector<uint8_t> &bytes);

/* IMPLEMENTATION:
================================================================================================= */

inline uint32_t big_be32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

/* The name the index knows a path by: without its folders, in lower case. 14-11-2026 */
inline std::string big_key_of(const std::string &path) {
    size_t slash = path.find_last_of("\\/");
    std::string key = slash == std::string::npos ? path : path.substr(slash + 1);
    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
        return (char)std::tolower(c);
    });
    return key;
}

/* Reads an archive's table of files, the bytes between its header and its first file.
14-11-2026 */
inline bool big_read_table(FILE *f, uint32_t &count, std::vector<uint8_t> &table) {
    uint8_t head[16];
    if (fread(head, 1, sizeof(head), f) != sizeof(head) || memcmp(head, "BIGF", 4) != 0)
        return false;
    count = big_be32(head + 8);
    uint32_t first = big_be32(head + 12);
    if (first < sizeof(head))
        return false;
    table.resize(first - sizeof(head));
    return fread(table.data(), 1, table.size(), f) == table.size();
}

inline int big_index_add(big_index_t &index, const std::string &archive_path) {
    FILE *f = fopen(archive_path.c_str(), "rb");
    if (!f)
        return -1;
    uint32_t count = 0;
    std::vector<uint8_t> table;
    bool ok = big_read_table(f, count, table);
    fclose(f);
    if (!ok)
        return -1;

    size_t pos = 0;
    int added = 0;
    for (uint32_t i = 0; i < count && pos + 8 < table.size(); i++, added++) {
        big_entry_t entry{archive_path, big_be32(&table[pos]), big_be32(&table[pos + 4])};
        pos += 8;
        size_t end = pos;
        while (end < table.size() && table[end] != 0)
            end++;
        index.by_name.emplace(big_key_of(std::string(table.begin() + pos, table.begin() + end)),
                entry);
        pos = end + 1;
    }
    return added;
}

inline int big_index_add_dir(big_index_t &index, const std::string &dir) {
    std::vector<std::string> archives;
    std::error_code ec;
    for (const auto &item : std::filesystem::directory_iterator(dir, ec)) {
        if (big_key_of(item.path().extension().string()) == ".big")
            archives.push_back(item.path().string());
    }
    std::sort(archives.begin(), archives.end());

    int read = 0;
    for (const std::string &archive : archives) {
        if (big_index_add(index, archive) >= 0)
            read++;
    }
    return read;
}

inline bool big_read(const big_index_t &index, const std::string &file_name,
        std::vector<uint8_t> &bytes)
{
    auto it = index.by_name.find(big_key_of(file_name));
    if (it == index.by_name.end())
        return false;
    FILE *f = fopen(it->second.archive.c_str(), "rb");
    if (!f)
        return false;
    bytes.resize(it->second.size);
    bool ok = fseek(f, (long)it->second.offset, SEEK_SET) == 0 &&
            fread(bytes.data(), 1, bytes.size(), f) == bytes.size();
    fclose(f);
    return ok;
}

#endif
