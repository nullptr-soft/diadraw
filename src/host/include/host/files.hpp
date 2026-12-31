#pragma once

// Files as native hosts read and write them. Paths are UTF-8 strings everywhere in DiaDraw (the
// shells, the CLI, JSON from MCP clients); these helpers convert them to and from
// std::filesystem::path so that non-ASCII names work on Windows too, where a narrow string would
// be read in the ANSI code page.

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace dd::host {

/// A UTF-8 path as a filesystem path. Never throws: on Windows ill-formed bytes become U+FFFD;
/// on POSIX the bytes are kept as they are, so names in other encodings still work.
[[nodiscard]] std::filesystem::path utf8_path(std::string_view path);
/// A filesystem path as UTF-8; empty when it has none (Windows names with lone surrogates).
[[nodiscard]] std::string path_utf8(const std::filesystem::path& path);

/// A file's bytes; nothing when it cannot be read or is a directory. `path` is UTF-8.
[[nodiscard]] std::optional<std::string> read_file(const std::string& path);
/// At most the first `limit` bytes of a file.
[[nodiscard]] std::optional<std::string> read_file(const std::string& path, std::size_t limit);
/// Writes `bytes` to `path` (UTF-8), creating its folder when missing; false when it cannot.
[[nodiscard]] bool write_file(const std::string& path, std::string_view bytes);

/// `path` with its links followed, when that is `folder` with its links followed or inside it;
/// nothing when it is elsewhere, or when either cannot be followed (nothing there, a link to
/// nothing, links that go round). What a folder from someone else holds does not get to say where
/// a file is read or written: file_beneath reads by this, and the `lib` commands write by it.
[[nodiscard]] std::optional<std::filesystem::path> path_beneath(
    const std::filesystem::path& folder, const std::filesystem::path& path);

/// The file that `asset`, a path written in a file someone else may have made, names beneath
/// `folder`, with links followed; nothing when there is none or it is elsewhere. An asset is a
/// relative path: one with a root or a drive (`/a`, and on Windows `C:/a` and `C:a`), one that
/// climbs out with `..`, and a link that leads out of the folder all name nothing.
[[nodiscard]] std::optional<std::filesystem::path> file_beneath(
    const std::filesystem::path& folder, std::string_view asset);

/// Whether a file name ends with `suffix` (lower case, such as `.svg`), ignoring ASCII case.
[[nodiscard]] bool ends_with_ci(std::string_view name, std::string_view suffix);

} // namespace dd::host
