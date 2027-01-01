#pragma once

// Responses in binable's format, and checks that several test files need.

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "app_driver.h"

namespace tonnenticker {

inline std::string file(const std::string& path) {
    std::ifstream file(path);
    std::stringstream content;
    content << file.rdbuf();
    TEST_ASSERT_FALSE_MESSAGE(content.str().empty(), "Fixture missing");
    return content.str();
}

// A real response for the town hall in Bremen, recorded on 31 December 2026.
inline std::string bremen() { return file("test/fixtures/binable_bremen_town_hall.json"); }

// A response in binable's format.
struct Dates {
    std::string key;
    std::vector<std::string> dates;
    std::string name = "Name von binable";
};
inline std::string response(const std::vector<Dates>& collections) {
    std::string names, lists;
    for (const Dates& type : collections) {
        std::string dates;
        for (const std::string& date : type.dates) {
            dates += (dates.empty() ? "\"" : ",\"") + date + "\"";
        }
        const std::string comma = names.empty() ? "" : ",";
        names += comma + "\"" + type.key + "\":\"" + type.name + "\"";
        lists += comma + "\"" + type.key + "\":{\"dates\":[" + dates + "],\"next\":null}";
    }
    return "{\"typeMap\":{" + names + "},\"collections\":{" + lists + "},\"empty\":false}";
}

inline void assert_texts(const AppDriver& app, std::vector<std::string> expected) {
    std::vector<std::string> actual = app.visible_texts();
    std::string all;
    for (const std::string& text : actual) all += "[" + text + "]";
    std::sort(expected.begin(), expected.end());
    std::sort(actual.begin(), actual.end());
    TEST_ASSERT_TRUE_MESSAGE(expected == actual, all.c_str());
}

inline void assert_layout(const AppDriver& app) {
    TEST_ASSERT_EQUAL_STRING("", app.layout_problem().c_str());
}

inline int count_color(const AppDriver& app, uint32_t rgb, Area area) {
    const uint16_t wanted = (rgb >> 19 & 0x1F) << 11 | (rgb >> 10 & 0x3F) << 5 | (rgb >> 3 & 0x1F);
    int count = 0;
    for (int y = area.y; y < area.y + area.height; ++y) {
        for (int x = area.x; x < area.x + area.width; ++x) {
            if (app.platform.pixel(x, y) == wanted) ++count;
        }
    }
    return count;
}

struct Known {
    const char* key;
    const char* german;
    const char* english;
};
inline const Known kKnown[] = {
    {"residualWaste", "Restmüll", "Residual waste"},
    {"residualWasteLessFrequent", "Restmüll (seltener)", "Residual waste (less often)"},
    {"residualWasteContainer", "Restmüll-Container", "Residual container"},
    {"residualWasteContainerLessFrequent", "Container (seltener)", "Container (less often)"},
    {"bio", "Bio", "Organic waste"},
    {"paper", "Papier", "Paper"},
    {"reusableMaterials", "Wertstoff", "Recyclables"},
    {"glassContainer", "Altglas", "Glass"},
    {"collectionStation", "Sammelstelle", "Collection point"},
    {"christmasTree", "Weihnachtsbaum", "Christmas tree"},
    {"toxic", "Schadstoffe", "Hazardous waste"},
    {"diaper", "Windeln", "Nappies"},
    {"hedgeTreeTrimming", "Heckenschnitt", "Hedge trimmings"},
    {"fleaMarket", "Trödelmarkt", "Flea market"},
};

}  // namespace tonnenticker
