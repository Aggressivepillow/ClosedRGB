// Build step (Windows): writes the program icon the exes carry.
#include "TrayArt.h"

#include <fstream>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const auto bytes = IconFile({16, 20, 24, 32, 40, 48, 64, 128, 256});
    std::ofstream out(argv[1], std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    return out ? 0 : 1;
}
