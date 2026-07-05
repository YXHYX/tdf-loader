// tdf-loader.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <filesystem>
#include <unordered_map>
#include <xmemory>
#include <windows.h>
struct Font_Info {
    char magic_constant[4];
    char font_name[20];
    char font_type;
    char space_count;
    int font_length;
    unsigned int maxX, maxY;
    unsigned int minX, minY;
};

using namespace std;
std::unique_ptr<std::unordered_map<char, std::vector<std::vector<std::pair<char, unsigned short>>>>> load_TDF(std::string path)
{
    std::filesystem::path filepath(path);

    if (!std::filesystem ::is_regular_file(filepath))
        throw "FONT::NOT_A_FILE_ERROR: " + filepath.string();

    std::ifstream f(filepath, std::ios_base::binary);
    if (!f.is_open())
        throw "FONT::OPEN_FAILED";

    Font_Info f_info;

    size_t length = std::filesystem::file_size(filepath);
    std::vector<char> fbytes(length);
    f.read(fbytes.data(), length);
    f.close();

    std::unique_ptr<std::unordered_map<char, std::vector<std::vector<std::pair<char, unsigned short>>>>> glyphs;

    glyphs = std::make_unique<std::unordered_map<char, std::vector<std::vector<std::pair<char, unsigned short>>>>>();

    // Look for the magic number start '\x55\xAA\x00\xFF'
    int start = 0;
    bool found = false;
    while (start < length - 4)
    {
        if (fbytes[start] == '\x55' && fbytes[start + 1] == '\xAA' &&
            fbytes[start + 2] == '\x00' && fbytes[start + 3] == '\xFF') {
            found = true;
            break;
        }
        start++;
    }

    if (!found) return nullptr; // Or throw header missing error

    // Load header metadata
    for (int i = 0; i < 4; i++)
        f_info.magic_constant[i] = fbytes[start + i];
    for (int i = 4; i < 20; i++)
        f_info.font_name[i - 4] = fbytes[start + i];

    f_info.font_type = fbytes[start + 21];
    f_info.space_count = fbytes[start + 22];

    // FIX: Safely combine little-endian bytes using unsigned cast and shift by 8
    uint8_t len_low = static_cast<uint8_t>(fbytes[start + 23]);
    uint8_t len_high = static_cast<uint8_t>(fbytes[start + 24]);
    f_info.font_length = len_low | (len_high << 8);

    int offsets_start = start + 25;
    std::vector<unsigned short> offsets(94);

    for (int i = 0; i < 94; i++) {
        // FIX: Handle sign-extension correctly here too
        uint8_t off_low = static_cast<uint8_t>(fbytes[offsets_start + (i * 2)]);
        uint8_t off_high = static_cast<uint8_t>(fbytes[offsets_start + (i * 2) + 1]);
        offsets[i] = off_low | (off_high << 8);
    }

    int data_start = start + 213;

    for (int i = 0; i < 94; i++)
    {
        int offset = offsets[i];

        // Empty character code mapping check

        int k = data_start + offset;
        if (offset == 0xFFFF)
            continue;
        //look for the minmax char_width if possible

        uint8_t char_width = static_cast<uint8_t>(fbytes[k]);
        uint8_t char_height = static_cast<uint8_t>(fbytes[k + 1]);

        if (f_info.minX > char_width)
            f_info.minX = char_width;
        if (f_info.maxX < char_width)
            f_info.maxX = char_width;

        if (f_info.minY > char_height)
            f_info.minY = char_height;
        if (f_info.maxY < char_height)
            f_info.maxY = char_height;

        std::vector<std::pair<char, unsigned short>> row;
        k += 2;
        while (k < length) {
            char readByte = fbytes[k];

            if (f_info.font_type == 2) { // Color Font
                if (!readByte) { // End of Entry
                    if (!row.empty())
                        (*glyphs)[33 + i].push_back(row);
                    break;
                }
                else if (readByte == 0x0D) { // New Row
                    (*glyphs)[33 + i].push_back(row);
                    row.clear();
                    k++;
                }
                else {
                    row.push_back(std::pair<char, unsigned short>(readByte, (fbytes[k + 1] % 16) | int(fbytes[k + 1] / 16) << 16));
                    k += 2; // Skip color attribute metadata slot byte
                }
            }
            else { // Outline or Block Font
                if (!readByte) {
                    if (!row.empty())
                        (*glyphs)[33 + i].push_back(row);
                    break;
                }
                else if (readByte == 0x0D) {
                    (*glyphs)[33 + i].push_back(row);
                    row.clear();
                    k++;
                }
                else {
                    row.push_back(std::pair<char, unsigned short>(readByte, 0));
                    k++;
                }
            }
        }
    }

    return glyphs;
}


int main()
{
    std::cout << "input .tdf file: ";
    std::string input;
    std::getline(std::cin, input);


    std::unique_ptr<std::unordered_map<char, std::vector<std::vector<std::pair<char, unsigned short>>>>> glyphs = std::move(load_TDF(input));
    
    if (glyphs == nullptr){
        std::cout << "error loading glyphs\n";
        return -1;
    }
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

    unsigned short defaultAttr = 0x000F;
    //lists all characters with attributes in cmd
    for (auto&& glyph : *glyphs) {

        SetConsoleTextAttribute(hConsole, 0x000F);
        std::cout << "Key \"" << glyph.first << "\" 's glyph:\n";

        //set the console attribute of said glyph 
        for (int i{}; i < glyph.second.size(); i++)
        {
            for (int j{}; j < glyph.second.at(i).size(); j++)
            {
                SetConsoleTextAttribute(hConsole, glyph.second.at(i).at(j).second);
                std::cout << glyph.second.at(i).at(j).first;
            }
            std::cout << '\n';
        }
    }

    SetConsoleTextAttribute(hConsole, 0x000F);
    std::cout << "Available keys: ";
    for (auto&& glyph : *glyphs) {
        std::cout << " \"" << glyph.first << "\",";
    }
}
