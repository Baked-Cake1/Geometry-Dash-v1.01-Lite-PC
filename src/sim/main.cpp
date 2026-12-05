#include "core/level_data.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

int main(int argc, char** argv) {
    std::string encoded;
    if (argc == 2) {
        encoded = argv[1];
    } else if (argc == 3 && std::string_view(argv[1]) == "--file") {
        std::ifstream input(argv[2], std::ios::binary);
        if (!input) {
            std::cerr << "Could not open level string: " << argv[2] << '\n';
            return 2;
        }
        encoded.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    } else {
        std::cerr << "Usage: gd101_sim \"1,1,2,100,3,80;1,8,2,200,3,80\"\n"
                  << "       gd101_sim --file path/to/serialized-level.txt\n"
                  << "Parses the recovered key/value, semicolon-separated level-string format.\n";
        return 2;
    }
    try {
        const auto objects = gd::core::parseLevelObjects(std::string_view(encoded));
        std::size_t positioned = 0;
        float max_x = 0.0f;
        for (const auto& object : objects) {
            if (object.has_position) {
                ++positioned;
                if (object.x > max_x) max_x = object.x;
            }
        }
        std::cout << "Parsed " << objects.size() << " record(s), " << positioned
                  << " positioned; maximum x=" << max_x << '\n';
        const auto displayed = objects.size() < 6 ? objects.size() : 6;
        for (std::size_t i = 0; i < displayed; ++i) {
            const auto& object = objects[i];
            std::cout << "id=" << object.object_id;
            if (object.has_position) {
                std::cout << " x=" << object.x << " y=" << object.y;
            } else {
                std::cout << " (level/settings record; no position)";
            }
            std::cout << " fields=" << object.fields.size() << '\n';
        }
    } catch (const gd::core::LevelParseError& error) {
        std::cerr << "Level parse error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
