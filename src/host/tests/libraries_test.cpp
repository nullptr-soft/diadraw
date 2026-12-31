// draw.io's stencil sets are not shipped (docs/decisions/drawio-stencils-are-not-shipped.md): the
// host finds them only where it is told to, never next to the executable or in the source tree.

#include "host/libraries.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <ostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/io/codec.hpp"
#include "diadraw/library/library.hpp"
#include "helpers.hpp"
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

    /// A folder of its own for a test, removed after it.
    class OwnFolder : public ::testing::Test {
    protected:
        void SetUp() override
        {
            const std::string name
                = ::testing::UnitTest::GetInstance()->current_test_info()->name();
            // Its own path, without links: the commands print it, and macOS's leads through one.
            root_ = fs::canonical(fs::temp_directory_path())
                / ("diadraw-library-" + name + "-" + std::to_string(std::random_device { }()));
            fs::remove_all(root_);
        }
        void TearDown() override
        {
            std::error_code ec;
            fs::remove_all(root_, ec);
        }

        fs::path root_;
    };

    /// A library's folder, beside another it must not read.
    class LibraryAssets : public OwnFolder {
    protected:
        void SetUp() override
        {
            OwnFolder::SetUp();
            library_ = root_ / "library";
            for (const char* file : { "library/a.svg", "library/icons/b.svg", "library/..c.svg",
                     "outside/d.svg", "library-too/e.svg" }) {
                write(file, kSvg);
            }
            write("library/icons/f.draw", "a = system");
            write("outside/g.draw", "secret = system");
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

    /// What `diadraw lib` writes to its error and output streams while it runs, and the code it
    /// gives.
    struct Said {
        int code = 0;
        std::string errors;
        std::string output;
    };
    Said lib(const std::vector<std::string>& args, const dd::host::LibOptions& options = { })
    {
        struct Redirect {
            std::ostream& stream;
            std::ostringstream text;
            std::streambuf* before = stream.rdbuf(text.rdbuf());
            explicit Redirect(std::ostream& of)
                : stream(of)
            {
            }
            Redirect(const Redirect&) = delete;
            Redirect& operator=(const Redirect&) = delete;
            ~Redirect() { stream.rdbuf(before); }
        };
        Redirect errors(std::cerr), output(std::cout);
        const int code = dd::host::run_lib(args, options);
        return { code, errors.text.str(), output.text.str() };
    }

    /// The names in `folder` that start with `prefix`.
    std::vector<std::string> names_starting(const fs::path& folder, std::string_view prefix)
    {
        std::vector<std::string> out;
        for (const auto& entry : fs::directory_iterator(folder)) {
            if (std::string name = path_utf8(entry.path().filename()); name.starts_with(prefix)) {
                out.push_back(std::move(name));
            }
        }
        return out;
    }

    using LibCommands = OwnFolder;

    // `lib build` takes the library `lib init` starts as it stands, its fragment included.
    TEST_F(LibCommands, InitStartsALibraryThatBuilds)
    {
        const std::string folder = path_utf8(root_ / "shapes");
        dd::host::LibOptions named;
        named.name = "team-shapes";
        ASSERT_EQ(lib({ "init", folder }, named).code, 0);

        dd::host::LibOptions options;
        options.output = path_utf8(root_ / "out.json");
        const Said built = lib({ "build", folder }, options);
        EXPECT_EQ(built.code, 0);
        EXPECT_EQ(built.errors, "");

        const auto text = dd::host::read_file(*options.output);
        ASSERT_TRUE(text);
        const auto bundle = dd::library::parse_bundle(*text);
        ASSERT_TRUE(bundle);
        EXPECT_EQ(bundle->string_at("name"), "team-shapes");
        const dd::Json* fragments = bundle->get("fragments");
        ASSERT_TRUE(fragments && fragments->get("pair"));
        // The fragment's elements have the library's shape as their kind, which the shape allows:
        // building checks that a fragment parses, not that the library has what it names.
        EXPECT_EQ(dd::library::expand_fragment(*fragments->get("pair"), { }, "team"),
            "a = team:example \"a\"\nb = team:example \"b\"\na -> b");
        const dd::library::LibrarySet set({ { dd::LibraryUse { "team-shapes", "^0.1", "team" },
            std::make_shared<const dd::Json>(*bundle) } });
        EXPECT_TRUE(set.has_kind("team:example"));
        EXPECT_FALSE(set.has_kind("team:missing"));
    }

    // A command that cannot write its file says which one and fails, and prints no line that
    // says the file is there.
    TEST_F(LibCommands, ACommandSaysWhichFileItCannotWrite)
    {
        const std::string folder = path_utf8(root_ / "shapes");
        ASSERT_EQ(lib({ "init", folder }).code, 0);
        // A file where the folder of the output would be.
        const fs::path taken = root_ / "taken";
        ASSERT_TRUE(write_file(path_utf8(taken), "x"));

        dd::host::LibOptions into;
        into.output = path_utf8(taken);
        const Said packed = lib({ "pack", folder }, into);
        EXPECT_EQ(packed.code, 1);
        EXPECT_EQ(packed.errors,
            "lib pack: cannot write " + path_utf8(taken / "shapes-0.1.0.ddlib") + "\n");
        EXPECT_EQ(packed.output, "");

        dd::host::LibOptions under;
        under.output = path_utf8(taken / "library.json");
        const Said built = lib({ "build", folder }, under);
        EXPECT_EQ(built.code, 1);
        EXPECT_EQ(
            built.errors, "lib build: cannot write " + path_utf8(taken / "library.json") + "\n");
        EXPECT_EQ(built.output, "");

        const Said started = lib({ "init", path_utf8(taken / "more") });
        EXPECT_EQ(started.code, 1);
        EXPECT_TRUE(started.errors.starts_with("lib init: cannot write ")) << started.errors;
        EXPECT_EQ(started.output, "");
        // The file in the way is as it was.
        EXPECT_EQ(dd::host::read_file(path_utf8(taken)), std::optional<std::string>("x"));
    }

    // `lib init` lists the files it wrote before the one it could not write.
    TEST_F(LibCommands, InitListsWhatItWroteBeforeAFileItCouldNotWrite)
    {
        // A file where the folder of the example shape would be.
        const fs::path folder = root_ / "half";
        ASSERT_TRUE(write_file(path_utf8(folder / "shapes"), "x"));
        const Said started = lib({ "init", path_utf8(folder) });
        EXPECT_EQ(started.code, 1);
        EXPECT_TRUE(started.errors.starts_with("lib init: cannot write ")) << started.errors;
        EXPECT_TRUE(started.output.starts_with("created ")) << started.output;
        EXPECT_TRUE(fs::exists(folder / dd::library::kManifestFile));
    }

    // Without `-o`, `build` and `pack` write into `dist` in the library's folder, over what a
    // run before left there, and leave nothing beside their files.
    TEST_F(LibCommands, BuildAndPackWriteIntoDistAndLeaveNothingBeside)
    {
        const fs::path folder = root_ / "shapes";
        ASSERT_EQ(lib({ "init", path_utf8(folder) }).code, 0);
        for (int run = 0; run < 2; ++run) {
            const Said built = lib({ "build", path_utf8(folder) });
            EXPECT_EQ(built.code, 0) << built.errors;
            const Said packed = lib({ "pack", path_utf8(folder) });
            EXPECT_EQ(packed.code, 0) << packed.errors;
        }
        const auto text = dd::host::read_file(path_utf8(folder / "dist" / "library.json"));
        ASSERT_TRUE(text);
        EXPECT_TRUE(dd::library::parse_bundle(*text));
        std::vector<std::string> names = names_starting(folder / "dist", "");
        std::ranges::sort(names);
        EXPECT_EQ(names, (std::vector<std::string> { "library.json", "shapes-0.1.0.ddlib" }));

        // A file where `dist` would be: the command says which file it cannot write.
        fs::remove_all(folder / "dist");
        ASSERT_TRUE(write_file(path_utf8(folder / "dist"), "x"));
        const Said blocked = lib({ "build", path_utf8(folder) });
        EXPECT_EQ(blocked.code, 1);
        EXPECT_EQ(blocked.errors,
            "lib build: cannot write " + path_utf8(folder / "dist" / "library.json") + "\n");
        EXPECT_EQ(dd::host::read_file(path_utf8(folder / "dist")), std::optional<std::string>("x"));
    }

    // The file in `dist` may be a second name of a file elsewhere (a hard link). The name is
    // given to the new file, and the file elsewhere keeps what it held.
    TEST_F(LibCommands, BuildDoesNotWriteIntoAFileThatDistSharesByAHardLink)
    {
        const fs::path folder = root_ / "shapes";
        ASSERT_EQ(lib({ "init", path_utf8(folder) }).code, 0);
        const fs::path precious = root_ / "precious.txt";
        ASSERT_TRUE(write_file(path_utf8(precious), "keep me"));
        fs::create_directory(folder / "dist");
        std::error_code ec;
        fs::create_hard_link(precious, folder / "dist" / "library.json", ec);
        if (ec) {
            GTEST_SKIP() << "no hard links here: " << ec.message();
        }
        const Said built = lib({ "build", path_utf8(folder) });
        EXPECT_EQ(built.code, 0) << built.errors;
        EXPECT_EQ(dd::host::read_file(path_utf8(precious)), std::optional<std::string>("keep me"));
        const auto text = dd::host::read_file(path_utf8(folder / "dist" / "library.json"));
        EXPECT_TRUE(text && dd::library::parse_bundle(*text));
    }

#if defined(__linux__)
    // A small file reaches the disk when it is closed, so a disk that is full shows only then.
    TEST_F(LibCommands, AWriteThatFailsWhenTheFileIsClosedIsSeen)
    {
        if (!fs::exists("/dev/full")) {
            GTEST_SKIP() << "no /dev/full here";
        }
        const std::string folder = path_utf8(root_ / "shapes");
        ASSERT_EQ(lib({ "init", folder }).code, 0);
        dd::host::LibOptions full;
        full.output = "/dev/full";
        const Said built = lib({ "build", folder }, full);
        EXPECT_EQ(built.code, 1);
        EXPECT_EQ(built.errors, "lib build: cannot write /dev/full\n");
        EXPECT_EQ(built.output, "");
    }
#endif

#if !defined(_WIN32)
    /// A project of the test's own to run `lib add` in: the working folder is the test's folder
    /// while this lives, with a lockfile there, so that no lockfile further up is found and
    /// written, and the cache is in the folder too.
    class OwnProject {
    public:
        explicit OwnProject(const fs::path& root)
            : before_(fs::current_path())
            , cache_("DIADRAW_CACHE", path_utf8(root / "cache"))
            , lockfile_(root / "diadraw-lock.json")
        {
            // Without its own lockfile the test must not go on: one further up would be written.
            if (!write_file(path_utf8(lockfile_), R"({"lockfileVersion":1,"libraries":{}})")) {
                throw std::runtime_error("cannot write " + path_utf8(lockfile_));
            }
            fs::current_path(root);
        }
        ~OwnProject()
        {
            std::error_code ec;
            fs::current_path(before_, ec);
        }
        OwnProject(const OwnProject&) = delete;
        OwnProject& operator=(const OwnProject&) = delete;

        [[nodiscard]] const fs::path& lockfile() const { return lockfile_; }
        /// What the lockfile holds now.
        [[nodiscard]] std::string pins() const
        {
            return dd::host::read_file(path_utf8(lockfile_)).value_or("");
        }

    private:
        fs::path before_;
        dd::test::ScopedEnv cache_;
        fs::path lockfile_;
    };

    // `lib add` stops at a cache it cannot write, before it pins the library in the lockfile.
    TEST_F(LibCommands, AddDoesNotPinALibraryItCouldNotPutInTheCache)
    {
        const std::string folder = path_utf8(root_ / "shapes");
        ASSERT_EQ(lib({ "init", folder }).code, 0);
        const OwnProject project(root_);
        const std::string before = project.pins();
        // A file where the cache's folder would be.
        ASSERT_TRUE(write_file(path_utf8(root_ / "cache"), "x"));
        const Said added = lib({ "add", folder });
        EXPECT_EQ(added.code, 1);
        EXPECT_TRUE(added.errors.starts_with("lib add: cannot write ")) << added.errors;
        EXPECT_EQ(added.output, "");
        EXPECT_EQ(project.pins(), before);
    }

    // The lockfile is written beside itself and moved into place, and nothing is left beside it.
    TEST_F(LibCommands, AddLeavesNothingBesideTheLockfile)
    {
        const std::string folder = path_utf8(root_ / "shapes");
        ASSERT_EQ(lib({ "init", folder }).code, 0);
        const OwnProject project(root_);
        const Said added = lib({ "add", folder });
        EXPECT_EQ(added.code, 0) << added.errors;
        EXPECT_NE(project.pins().find("\"shapes@^0.1.0\""), std::string::npos) << project.pins();
        EXPECT_EQ(names_starting(root_, "diadraw-lock.json"),
            (std::vector<std::string> { "diadraw-lock.json" }));
    }

    // A lockfile that is a link is replaced by a file: the file it led to is not written. A folder
    // from elsewhere can hold such a link.
    TEST_F(LibCommands, AddDoesNotWriteThroughALockfileThatIsALink)
    {
        const std::string folder = path_utf8(root_ / "shapes");
        ASSERT_EQ(lib({ "init", folder }).code, 0);
        const OwnProject project(root_);
        const fs::path elsewhere = root_ / "precious.json";
        ASSERT_TRUE(write_file(path_utf8(elsewhere), project.pins()));
        fs::remove(project.lockfile());
        fs::create_symlink(elsewhere, project.lockfile());
        const std::string before = dd::host::read_file(path_utf8(elsewhere)).value_or("");

        const Said added = lib({ "add", folder });
        EXPECT_EQ(added.code, 0) << added.errors;
        EXPECT_EQ(dd::host::read_file(path_utf8(elsewhere)), std::optional<std::string>(before));
        EXPECT_FALSE(fs::is_symlink(project.lockfile()));
        EXPECT_NE(project.pins().find("\"shapes@^0.1.0\""), std::string::npos) << project.pins();
    }

    // A lockfile that cannot be replaced keeps what it held, and nothing is left beside it.
    TEST_F(LibCommands, AddSaysWhenItCannotWriteTheLockfile)
    {
        const std::string folder = path_utf8(root_ / "shapes");
        ASSERT_EQ(lib({ "init", folder }).code, 0);
        const OwnProject project(root_);
        // A folder where the lockfile is: a file cannot be moved onto it.
        fs::remove(project.lockfile());
        fs::create_directory(project.lockfile());
        // A lockfile further up would be found and written in its place.
        if (const auto found = dd::host::find_lockfile(path_utf8(root_));
            found && !fs::equivalent(dd::host::utf8_path(*found), project.lockfile())) {
            GTEST_SKIP() << *found << " would be written";
        }
        const Said added = lib({ "add", folder });
        EXPECT_EQ(added.code, 1);
        EXPECT_TRUE(added.errors.starts_with("lib add: cannot write ")) << added.errors;
        EXPECT_TRUE(added.errors.ends_with("diadraw-lock.json\n")) << added.errors;
        EXPECT_EQ(added.output, "");
        EXPECT_TRUE(fs::is_directory(project.lockfile()));
        EXPECT_EQ(names_starting(root_, "diadraw-lock.json"),
            (std::vector<std::string> { "diadraw-lock.json" }));
    }

    // A library's folder may come from elsewhere, with a link where `build` or `pack` writes
    // without `-o`. The link is replaced by the file: the file it led to is not written, and a
    // link to nothing makes no file where it points.
    TEST_F(LibCommands, BuildAndPackDoNotWriteThroughALinkInDist)
    {
        const fs::path folder = root_ / "shapes";
        ASSERT_EQ(lib({ "init", path_utf8(folder) }).code, 0);
        const fs::path precious = root_ / "precious.txt";
        ASSERT_TRUE(write_file(path_utf8(precious), "keep me"));
        const fs::path nowhere = root_ / "made-by-a-link.txt";
        fs::create_directory(folder / "dist");
        fs::create_symlink(precious, folder / "dist" / "library.json");
        fs::create_symlink(nowhere, folder / "dist" / "shapes-0.1.0.ddlib");

        const Said built = lib({ "build", path_utf8(folder) });
        EXPECT_EQ(built.code, 0) << built.errors;
        const Said packed = lib({ "pack", path_utf8(folder) });
        EXPECT_EQ(packed.code, 0) << packed.errors;

        EXPECT_EQ(dd::host::read_file(path_utf8(precious)), std::optional<std::string>("keep me"));
        EXPECT_FALSE(fs::exists(nowhere));
        for (const char* name : { "library.json", "shapes-0.1.0.ddlib" }) {
            EXPECT_FALSE(fs::is_symlink(folder / "dist" / name)) << name;
            EXPECT_TRUE(fs::is_regular_file(folder / "dist" / name)) << name;
        }
        const auto text = dd::host::read_file(path_utf8(folder / "dist" / "library.json"));
        EXPECT_TRUE(text && dd::library::parse_bundle(*text));
    }

    // A `dist` that is a link out of the library's folder is not written into. The place it
    // leads to is the user's to name with `-o`, which writes there as before.
    TEST_F(LibCommands, BuildAndPackRefuseADistThatLeadsOutOfTheLibrary)
    {
        const fs::path folder = root_ / "shapes";
        ASSERT_EQ(lib({ "init", path_utf8(folder) }).code, 0);
        const fs::path elsewhere = root_ / "elsewhere";
        fs::create_directory(elsewhere);
        fs::create_directory_symlink(elsewhere, folder / "dist");

        const std::string refusal = path_utf8(folder / "dist")
            + " is a link that does not lead to a folder inside the library; name the output "
              "with -o\n";
        const Said built = lib({ "build", path_utf8(folder) });
        EXPECT_EQ(built.code, 1);
        EXPECT_EQ(built.errors, "lib build: " + refusal);
        EXPECT_EQ(built.output, "");
        const Said packed = lib({ "pack", path_utf8(folder) });
        EXPECT_EQ(packed.code, 1);
        EXPECT_EQ(packed.errors, "lib pack: " + refusal);
        EXPECT_TRUE(fs::is_empty(elsewhere));

        // A link to nothing is refused as well, outside the library or in it: writing through
        // it would make the folder. So is a link to the folder above.
        for (const fs::path& to : { root_ / "not-there", folder / "not-there", fs::path("..") }) {
            fs::remove(folder / "dist");
            fs::create_directory_symlink(to, folder / "dist");
            EXPECT_EQ(lib({ "build", path_utf8(folder) }).errors, "lib build: " + refusal) << to;
            EXPECT_EQ(lib({ "pack", path_utf8(folder) }).errors, "lib pack: " + refusal) << to;
        }
        EXPECT_FALSE(fs::exists(root_ / "not-there"));
        EXPECT_FALSE(fs::exists(folder / "not-there"));
        EXPECT_FALSE(fs::exists(root_ / "library.json"));

        // A `dist` that is a link to a folder inside the library is the library's own.
        fs::remove(folder / "dist");
        fs::create_directory(folder / "out");
        fs::create_directory_symlink(folder / "out", folder / "dist");
        EXPECT_EQ(lib({ "build", path_utf8(folder) }).code, 0);
        EXPECT_TRUE(fs::is_regular_file(folder / "out" / "library.json"));

        dd::host::LibOptions named;
        named.output = path_utf8(elsewhere);
        const Said there = lib({ "pack", path_utf8(folder) }, named);
        EXPECT_EQ(there.code, 0) << there.errors;
        EXPECT_TRUE(fs::is_regular_file(elsewhere / "shapes-0.1.0.ddlib"));
    }

    // `lib init` in a folder that holds links: a file's place that is a link, even to nothing,
    // counts as a file that is there, and a folder that is a link out of the library is not
    // written into.
    TEST_F(LibCommands, InitDoesNotWriteThroughALink)
    {
        const fs::path folder = root_ / "shapes";
        const fs::path elsewhere = root_ / "elsewhere";
        fs::create_directories(folder);
        fs::create_directories(elsewhere);
        fs::create_symlink(elsewhere / "made-by-a-link.md", folder / "README.md");
        const Said started = lib({ "init", path_utf8(folder) });
        EXPECT_EQ(started.code, 0) << started.errors;
        EXPECT_TRUE(fs::is_empty(elsewhere));
        EXPECT_TRUE(fs::is_symlink(folder / "README.md"));
        EXPECT_TRUE(fs::is_regular_file(folder / "shapes" / "example.svg"));

        const fs::path linked = root_ / "linked";
        fs::create_directory(linked);
        fs::create_directory_symlink(elsewhere, linked / "shapes");
        const Said refused = lib({ "init", path_utf8(linked) });
        EXPECT_EQ(refused.code, 1);
        EXPECT_EQ(refused.errors,
            "lib init: " + path_utf8(linked / "shapes")
                + " is a link that does not lead to a folder inside the library\n");
        // The manifest came first and is listed; nothing went where the link leads.
        EXPECT_TRUE(refused.output.starts_with("created ")) << refused.output;
        EXPECT_TRUE(fs::is_empty(elsewhere));

        // A file of the right name where the link leads is not taken for the library's own.
        ASSERT_TRUE(write_file(path_utf8(elsewhere / "pair.draw"), "theirs"));
        const fs::path third = root_ / "third";
        fs::create_directories(third);
        fs::create_directory_symlink(elsewhere, third / "fragments");
        const Said taken = lib({ "init", path_utf8(third) });
        EXPECT_EQ(taken.code, 1);
        EXPECT_EQ(taken.errors,
            "lib init: " + path_utf8(third / "fragments")
                + " is a link that does not lead to a folder inside the library\n");
        EXPECT_EQ(dd::host::read_file(path_utf8(elsewhere / "pair.draw")),
            std::optional<std::string>("theirs"));

        // The folder the user names is theirs: a link to nothing there is a folder that cannot
        // be written into, and says which file.
        fs::create_directory_symlink(root_ / "not-there", root_ / "named");
        const Said named = lib({ "init", path_utf8(root_ / "named") });
        EXPECT_EQ(named.code, 1);
        EXPECT_TRUE(named.errors.starts_with("lib init: cannot write ")) << named.errors;
        EXPECT_FALSE(fs::exists(root_ / "not-there"));
    }
#endif

    // `lib add` of a built library with a fault in its manifest says which fault, so that the
    // file's author can mend it. Of a file that is no library it says only that.
    TEST_F(LibCommands, AddSaysWhyABuiltLibraryIsRefused)
    {
        const std::string bundle
            = R"({"format":"diadraw-library","formatVersion":1,"name":"team","version":"1.0.0",)"
              R"("license":"MIT","shapes":{"store":{"base":"rect","kind":"database",)"
              R"("facts":{"fill":{"type":"text"}}}}})";
        const std::string fault = " is not a DiaDraw library: shapes.store.facts.fill: \"fill\" is "
                                  "a style key, a look written in a style rule, and cannot be a "
                                  "fact\n";
        const std::string faulty = path_utf8(root_ / "faulty.json");
        ASSERT_TRUE(write_file(faulty, bundle));
        const Said refused = lib({ "add", faulty });
        EXPECT_EQ(refused.code, 1);
        EXPECT_EQ(refused.errors, "lib add: " + faulty + fault);
        EXPECT_EQ(refused.output, "");

        // A packed library (`.ddlib`) is the same text, gzipped.
        const std::string packed = path_utf8(root_ / "faulty.ddlib");
        ASSERT_TRUE(write_file(packed, dd::io::gzip(bundle)));
        const Said unpacked = lib({ "add", packed });
        EXPECT_EQ(unpacked.code, 1);
        EXPECT_EQ(unpacked.errors, "lib add: " + packed + fault);

        const std::string other = path_utf8(root_ / "other.json");
        ASSERT_TRUE(write_file(other, R"({"name":"team"})"));
        const Said none = lib({ "add", other });
        EXPECT_EQ(none.code, 1);
        EXPECT_EQ(none.errors, "lib add: " + other + " is not a DiaDraw library\n");
    }

    // The CLI fetches nothing, and says so for a URL instead of looking for a file of that name.
    TEST_F(LibCommands, AddSaysThatAUrlIsNotFetched)
    {
        const std::string url = "https://example.com/libs/team-shapes-0.1.0.ddlib";
        const Said said = lib({ "add", url });
        EXPECT_EQ(said.code, 1);
        EXPECT_EQ(said.errors, "lib add: " + url + ": the native CLI does not fetch URLs\n");
    }

} // namespace

} // namespace libraries_test
