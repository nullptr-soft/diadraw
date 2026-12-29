// A document's `import` lines read files next to it on the command line (host::analyze).

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include "helpers.hpp"
#include "host/diagram.hpp"

namespace imports_test {

using namespace dd;
using namespace dd::host;

namespace {

    namespace fs = std::filesystem;

    /// A fresh folder with `shared/people.draw` in it, removed afterwards.
    struct Folder {
        fs::path root = fs::temp_directory_path()
            / ("diadraw-imports-test-"
                + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        dd::test::RemoveDirectory remove { root };

        Folder()
        {
            fs::create_directories(root / "shared");
            write("shared/people.draw", "model {\n  customer = person \"Customer\"\n}\n");
        }
        void write(const std::string& name, const std::string& text) const
        {
            std::ofstream(root / name) << text;
        }
        [[nodiscard]] std::string file(const std::string& name) const
        {
            return (root / name).string();
        }
    };

    constexpr const char* kMain = "import \"shared/people.draw\"\nmodel {\n  shop = system "
                                  "\"Shop\"\n  customer -> shop\n}\n";

    TEST(Imports, TheCommandLineReadsThemNextToTheFile)
    {
        const Folder folder;
        const Analysis a = analyze(kMain, folder.file("main.draw"));
        EXPECT_EQ(a.errors, 0) << (a.parse.diagnostics.empty()
                ? ""
                : a.parse.diagnostics.front().message);
        EXPECT_TRUE(a.parse.model.elements.contains("customer"));
        // A text in no file cannot say where they are.
        EXPECT_GE(analyze(kMain).errors, 1);
    }

} // namespace
} // namespace imports_test
