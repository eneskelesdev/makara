// SPDX-License-Identifier: GPL-3.0-or-later
// Linked into every C++ test executable (makara_add_test SOURCES). Under CTest, tests run through
// support/run_isolated.sh, which exports MAKARA_TEST_ISOLATED=1 and a private profile. A test started directly
// (./build/dev/tests/tst_x -v2) would otherwise use the real ~/.local/share/makara, ~/.config/makara and ~/.cache, so
// before main() this object builds the same sandbox: $TMPDIR/makara-<test>.XXXXXX with data, config, XDG_*_HOME and tmp
// directories, exports the same variables (plus MAKARA_TEST_DIRECT=1) and removes the tree when the process exits.
// MAKARA_KEEP_TEST_DIRS=1 keeps it, as with the launcher. Plain POSIX on purpose: it runs during static initialisation.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

class DirectRunIsolation
{
public:
    DirectRunIsolation()
    {
        const char *isolated = std::getenv("MAKARA_TEST_ISOLATED");
        if (isolated != nullptr && *isolated != '\0') {
            return; // run_isolated.sh (or an isolated parent test) already provides the sandbox
        }
        const char *tmp = std::getenv("TMPDIR");
        const std::string base = (tmp != nullptr && *tmp != '\0') ? tmp : "/tmp";
        std::string pattern = base + "/makara-" + program_invocation_short_name + ".XXXXXX";
        if (mkdtemp(pattern.data()) == nullptr) {
            std::fprintf(stderr, "DirectRunIsolation: mkdtemp(%s) failed (errno %d); refusing to run unisolated\n",
                         pattern.c_str(), errno);
            std::_Exit(3);
        }
        m_root = pattern;
        const struct
        {
            const char *variable;
            const char *directory;
        } layout[] = {
            {"MAKARA_DATA_DIR", "data"},
            {"MAKARA_CONFIG_DIR", "config"},
            {"XDG_DATA_HOME", "xdg-data"},
            {"XDG_CONFIG_HOME", "xdg-config"},
            {"XDG_CACHE_HOME", "xdg-cache"},
            {"XDG_STATE_HOME", "xdg-state"},
            {"TMPDIR", "tmp"},
        };
        for (const auto &entry : layout) {
            const std::filesystem::path dir = std::filesystem::path(m_root) / entry.directory;
            std::error_code error;
            std::filesystem::create_directory(dir, error);
            if (error) {
                std::fprintf(stderr, "DirectRunIsolation: cannot create %s\n", dir.c_str());
                std::_Exit(3);
            }
            setenv(entry.variable, dir.c_str(), 1);
        }
        setenv("MAKARA_TEST_ISOLATED", "1", 1);
        setenv("MAKARA_TEST_DIRECT", "1", 1);
        setenv("MAKARA_TEST_ROOT", m_root.c_str(), 1);
    }

    ~DirectRunIsolation()
    {
        if (m_root.empty()) {
            return;
        }
        const char *keep = std::getenv("MAKARA_KEEP_TEST_DIRS");
        if (keep != nullptr && std::string(keep) == "1") {
            std::fprintf(stderr, "kept test directory: %s\n", m_root.c_str());
            return;
        }
        std::error_code error;
        std::filesystem::remove_all(m_root, error);
    }

    DirectRunIsolation(const DirectRunIsolation &) = delete;
    DirectRunIsolation &operator=(const DirectRunIsolation &) = delete;

private:
    std::string m_root;
};

// Constructed before main() (and before any QCoreApplication / QStandardPaths lookup in it).
const DirectRunIsolation s_directRunIsolation;

} // namespace
