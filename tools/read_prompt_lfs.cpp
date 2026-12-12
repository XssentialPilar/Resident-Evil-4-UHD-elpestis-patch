// Standalone build helper. Provide the re4-lfs-memory header on the include path.
#include "lfs_decompress.h"
#include <cstdio>
#include <io.h>
#include <fcntl.h>

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2 || _setmode(_fileno(stdout), _O_BINARY) < 0) return 1;
    FILE* file = _wfopen(argv[1], L"rb");
    if (!file || std::fseek(file, 0, SEEK_END)) return 2;
    long size = std::ftell(file);
    if (size <= 0) return 3;
    std::rewind(file);
    std::vector<char> data(size);
    size_t count = std::fread(data.data(), 1, data.size(), file);
    std::fclose(file);
    if (count != data.size()) return 4;
    auto result = LfsDecompressor::Decompress(data);
    if (result.empty()) return 5;
    return std::fwrite(result.data(), 1, result.size(), stdout) == result.size() ? 0 : 6;
}
