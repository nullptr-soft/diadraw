// draw.io's cell styles, parsed: drawio_style.hpp's parse_style, which the import and the export
// share.

#include "drawio_style.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dd::io {

void drawio::parse_style(const std::string& style, std::vector<std::string>& names, Values& values)
{
    std::size_t start = 0;
    while (start <= style.size()) {
        auto end = style.find(';', start);
        if (end == std::string::npos) {
            end = style.size();
        }
        std::string part = style.substr(start, end - start);
        if (!part.empty()) {
            auto eq = part.find('=');
            if (eq == std::string::npos) {
                if (std::find(names.begin(), names.end(), part) == names.end()) {
                    names.push_back(part);
                }
            } else {
                std::string key = part.substr(0, eq), value = part.substr(eq + 1);
                bool replaced = false;
                for (auto& [k, v] : values) {
                    if (k == key) {
                        v = value;
                        replaced = true;
                    }
                }
                if (!replaced) {
                    values.emplace_back(std::move(key), std::move(value));
                }
            }
        }
        start = end + 1;
    }
}

} // namespace dd::io
