#pragma once

// What one import may read through its includes: files that include each other, or a few that
// include each other many times over, would otherwise keep it busy until memory or the stack ends.

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/io/builder.hpp"

namespace dd::io {

class IncludeBudget {
public:
    /// Counts what an include read. False once that is more than an import may read.
    [[nodiscard]] bool take(const std::vector<IncludedFile>& files)
    {
        files_ += files.size();
        for (const IncludedFile& f : files) {
            // Never past one more than the limit, so that a 32-bit sum cannot wrap.
            bytes_ += std::min(f.text.size(), kMaxIncludedBytes + 1 - bytes_);
        }
        return !spent();
    }

    /// Nothing more is read: ask before reading.
    [[nodiscard]] bool spent() const
    {
        return files_ > kMaxIncludedFiles || bytes_ > kMaxIncludedBytes;
    }

    /// Starts on the file `key` names; call `leave` after it. An answer is why not: the file is
    /// being read already, or the includes are nested too deep. An empty key is never a repeat.
    [[nodiscard]] std::optional<std::string> enter(std::string key)
    {
        if (!key.empty() && std::ranges::find(open_, key) != open_.end()) {
            return "it includes itself";
        }
        if (open_.size() >= kMaxIncludeDepth) {
            return "nested more than " + std::to_string(kMaxIncludeDepth) + " deep";
        }
        open_.push_back(std::move(key));
        return std::nullopt;
    }
    /// Ends the file that the last successful `enter` started. Call it only when `enter` returned
    /// nothing.
    void leave() { open_.pop_back(); }

    /// Why nothing more is read, for the report.
    [[nodiscard]] static std::string spent_message()
    {
        return "Includes left out: an import reads at most " + std::to_string(kMaxIncludedFiles)
            + " files and " + std::to_string(kMaxIncludedBytes / (1024 * 1024)) + " MB";
    }

private:
    std::vector<std::string> open_;
    std::size_t files_ = 0;
    std::size_t bytes_ = 0;
};

} // namespace dd::io
