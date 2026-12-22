#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace Desktop::Session {
    // Window management state remembered for one toplevel of an xdg-session-management session.
    struct SToplevelState {
        uint32_t    workspaceID = 0; // numbered workspace id, 0 for named / special workspaces
        std::string workspaceName;   // addressable name, "special:x" for special workspaces
        std::string monitor;         // connector name
        bool        floating = false;
        double      x = 0, y = 0, w = 0, h = 0; // last floating box, relative to the monitor
        bool        fullscreen = false;
        bool        maximized  = false;
        bool        pinned     = false;

        // workspace in window rule syntax, empty when nothing usable is stored
        std::string workspaceRuleString() const;

        bool        operator==(const SToplevelState&) const = default;
    };

    // Persists session state as one JSON file per session id. Disk errors and corrupt files are logged and ignored.
    class CSessionStore {
      public:
        // an empty dir keeps everything in memory
        explicit CSessionStore(std::filesystem::path dir);

        // $XDG_STATE_HOME/hypr/sessions, falling back to ~/.local/state/hypr/sessions. Empty if neither is usable.
        static std::filesystem::path defaultDir();
        static bool                  isValidUTF8(std::string_view str);
        // only ids this store generates are valid, which also keeps client strings out of file paths
        static bool                   isValidID(std::string_view id);

        std::string                   generateID();
        bool                          exists(const std::string& id);
        std::optional<SToplevelState> get(const std::string& id, const std::string& name);
        void                          set(const std::string& id, const std::string& name, const SToplevelState& state);
        void                          removeToplevel(const std::string& id, const std::string& name);
        void                          rename(const std::string& id, const std::string& from, const std::string& to);
        void                          removeSession(const std::string& id);

        // writes every changed session (temp file + rename)
        void flush();

      private:
        using SSession = std::map<std::string, SToplevelState>;

        SSession*                                 load(const std::string& id);
        std::filesystem::path                     pathFor(const std::string& id) const;
        void                                      write(const std::string& id, const SSession& session);

        std::filesystem::path                     m_dir;
        std::unordered_map<std::string, SSession> m_sessions;
        std::unordered_set<std::string>           m_dirty;
    };
}
