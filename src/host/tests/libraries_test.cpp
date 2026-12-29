// draw.io's stencil sets are not shipped (docs/decisions/drawio-stencils-are-not-shipped.md): the
// host finds them only where it is told to, never next to the executable or in the source tree.

#include "host/libraries.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <string_view>
#include <system_error>

#include "diadraw/base/json.hpp"
#include "diadraw/library/library.hpp"
#include "host/files.hpp"

namespace libraries_test {

namespace fs = std::filesystem;
using dd::host::file_beneath;
using dd::host::path_utf8;
using dd::host::write_file;

namespace {

    TEST(Libraries, DrawioSetsAreNotFoundWithoutAnExplicitCopy)
    {
        if (const char* dir = std::getenv("DIADRAW_DRAWIO"); dir && *dir) {
            GTEST_SKIP() << "$DIADRAW_DRAWIO is set";
        }
        EXPECT_EQ(dd::host::drawio_index(), nullptr);
    }

    /// A folder of its own for a test, beside another it must not read.
    class LibraryAssets : public ::testing::Test {
    protected:
        void SetUp() override
        {
            const std::string name
                = ::testing::UnitTest::GetInstance()->current_test_info()->name();
            root_ = fs::temp_directory_path()
                / ("diadraw-library-assets-" + name + "-"
                    + std::to_string(std::random_device { }()));
            fs::remove_all(root_);
            library_ = root_ / "library";
            for (const char* file : { "library/a.svg", "library/icons/b.svg", "library/..c.svg",
                     "outside/d.svg", "library-too/e.svg" }) {
                write(file, kSvg);
            }
            write("library/icons/f.draw", "a = system");
            write("outside/g.draw", "secret = system");
        }
        void TearDown() override
        {
            std::error_code ec;
            fs::remove_all(root_, ec);
        }

        void write(const std::string& path, std::string_view text) const
        {
            ASSERT_TRUE(write_file(path_utf8(root_ / path), text));
        }

        /// Whether the library builds with `asset` as a shape's, a part's or a fragment's file.
        [[nodiscard]] bool builds(const std::string& member, const std::string& asset) const
        {
            dd::Json entry = dd::Json::object();
            entry.set(member == "fragments" ? "text" : "svg", dd::Json(asset));
            dd::Json entries = dd::Json::object();
            entries.set("x", entry);
            dd::Json manifest
                = *dd::Json::parse(R"({"name":"test","version":"1.0.0","license":"MIT"})");
            manifest.set(member, entries);
            write("library/" + std::string(dd::library::kManifestFile), manifest.dump());
            dd::host::LibOptions options;
            options.output = path_utf8(root_ / "out.json");
            return dd::host::run_lib({ "build", path_utf8(library_) }, options) == 0;
        }

        static constexpr std::string_view kSvg
            = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 1 1\"><path/></svg>";
        fs::path root_;
        fs::path library_;
    };

    TEST_F(LibraryAssets, AreReadBeneathTheLibraryOnly)
    {
        const std::string absolute = path_utf8(root_ / "outside" / "d.svg");
        for (const char* member : { "shapes", "parts" }) {
            SCOPED_TRACE(member);
            for (const char* inside :
                { "a.svg", "./a.svg", "icons/b.svg", "icons/../a.svg", "..c.svg" }) {
                EXPECT_TRUE(builds(member, inside)) << inside;
            }
            for (const auto& outside : { std::string("../outside/d.svg"),
                     std::string("icons/../../outside/d.svg"), std::string("../library/a.svg"),
                     std::string("../library-too/e.svg"), std::string(".."), std::string("."),
                     std::string("icons"), std::string("missing.svg"), absolute }) {
                EXPECT_FALSE(builds(member, outside)) << outside;
            }
        }
        EXPECT_TRUE(builds("fragments", "icons/f.draw"));
        EXPECT_FALSE(builds("fragments", "../outside/g.draw"));
        EXPECT_FALSE(builds("fragments", path_utf8(root_ / "outside" / "g.draw")));
    }

    TEST_F(LibraryAssets, HaveALargestSize)
    {
        const std::string svg(kSvg);
        const std::string padding(dd::host::kMaxAssetBytes - svg.size(), ' ');
        write("library/large.svg", svg + padding);
        EXPECT_TRUE(builds("shapes", "large.svg"));
        write("library/large.svg", svg + padding + " ");
        EXPECT_FALSE(builds("shapes", "large.svg"));
    }

    TEST_F(LibraryAssets, AnErrorOrAnEmptyPathNamesNothing)
    {
        EXPECT_FALSE(file_beneath(library_, ""));
        EXPECT_FALSE(file_beneath(root_ / "missing", "a.svg"));
        EXPECT_FALSE(file_beneath(library_, "a.svg/b.svg"));
        EXPECT_FALSE(file_beneath(library_, std::string(100'000, 'x')));
        // The folder may be written with a slash at its end, or through `..`.
        EXPECT_TRUE(file_beneath(library_ / "", "a.svg"));
        EXPECT_TRUE(file_beneath(library_ / "icons" / "..", "a.svg"));
    }

#ifdef _WIN32
    TEST_F(LibraryAssets, NameNoOtherDriveOnWindows)
    {
        const std::string drive = library_.root_name().string();
        const std::string other = drive == "D:" ? "C:" : "D:";
        for (const auto& outside : { other + "\\d.svg", other + "/d.svg", other + "d.svg",
                 drive + "a.svg", std::string("\\a.svg"), std::string("/a.svg"),
                 std::string("..\\outside\\d.svg"), std::string("icons\\..\\..\\outside\\d.svg"),
                 std::string("\\\\localhost\\share\\d.svg"), std::string("NUL") }) {
            EXPECT_FALSE(file_beneath(library_, outside)) << outside;
            EXPECT_FALSE(builds("shapes", outside)) << outside;
            EXPECT_FALSE(builds("parts", outside)) << outside;
        }
        EXPECT_FALSE(builds("fragments", other + "\\g.draw"));
        EXPECT_TRUE(builds("shapes", "icons\\b.svg"));
    }
#endif

    TEST_F(LibraryAssets, ALinkMayNotLeadOut)
    {
        std::error_code ec;
        fs::create_symlink(root_ / "outside" / "d.svg", library_ / "file.svg", ec);
        if (ec) {
            GTEST_SKIP() << "links need a right this user does not have on Windows";
        }
        fs::create_directory_symlink(root_ / "outside", library_ / "folder");
        fs::create_symlink("a.svg", library_ / "inside.svg");
        fs::create_symlink("loop.svg", library_ / "loop.svg");
        EXPECT_FALSE(builds("shapes", "file.svg"));
        EXPECT_FALSE(builds("parts", "folder/d.svg"));
        EXPECT_FALSE(builds("fragments", "folder/g.draw"));
        EXPECT_FALSE(builds("shapes", "loop.svg"));
        EXPECT_TRUE(builds("shapes", "inside.svg"));
#ifdef _WIN32
        // To another drive, where there is one with a file in it.
        for (const char* drive : { "C:\\", "D:\\" }) {
            if (library_.root_path() == drive || !fs::exists(drive, ec)) {
                continue;
            }
            const fs::path link = library_ / "drive";
            fs::create_directory_symlink(drive, link, ec);
            for (const auto& entry : fs::directory_iterator(drive, ec)) {
                if (entry.is_regular_file(ec)) {
                    const std::string name = path_utf8(entry.path().filename());
                    EXPECT_FALSE(file_beneath(library_, "drive/" + name)) << name;
                }
            }
            fs::remove(link, ec); // the link, before the folder is removed with all in it
        }
#endif
        // The library itself may be reached through a link.
        fs::create_directory_symlink(library_, root_ / "link");
        EXPECT_TRUE(file_beneath(root_ / "link", "a.svg"));
    }

} // namespace

} // namespace libraries_test
