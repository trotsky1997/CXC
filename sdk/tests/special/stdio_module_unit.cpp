// SPDX-License-Identifier: Apache-2.0
import std;
int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    char text[8];
    if (std::snprintf(text, sizeof(text), "%04d", 7) != 4 || text[0] != '0' || text[3] != '7') return 1;
    std::FILE* file = std::fopen(argv[1], "w+b");
    if (!file) return 1;
    if (std::fprintf(file, "%s:%d", text, 8) != 6 || std::fseek(file, 0, 0) != 0) return 1;
    char actual[8]{};
    if (std::fread(actual, 1, 6, file) != 6 || actual[0] != '0' || actual[3] != '7' || actual[5] != '8') return 1;
    return std::fclose(file) == 0 ? 0 : 1;
}
