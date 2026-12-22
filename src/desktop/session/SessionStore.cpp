#include "SessionStore.hpp"

#include "../../debug/log/Logger.hpp"
#include "../../helpers/memory/Memory.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <random>

#include <glaze/glaze.hpp>
#include <hyprutils/os/FileDescriptor.hpp>

using namespace Desktop::Session;

namespace Desktop::Session {
    struct SSessionFile {
        int                                   version = 1;
        std::map<std::string, SToplevelState> toplevels;
    };
}

std::string SToplevelState::workspaceRuleString() const {
    if (workspaceName.starts_with("special:"))
        return workspaceName;
    if (workspaceID > 0)
        return std::to_string(workspaceID);
    if (!workspaceName.empty())
        return "name:" + workspaceName;
    return "";
}

CSessionStore::CSessionStore(std::filesystem::path dir) : m_dir(std::move(dir)) {
    ;
}

std::filesystem::path CSessionStore::defaultDir() {
    if (const auto STATE = getenv("XDG_STATE_HOME"); STATE && std::filesystem::path{STATE}.is_absolute())
        return std::filesystem::path{STATE} / "hypr" / "sessions";

    if (const auto HOME = getenv("HOME"); HOME && *HOME)
        return std::filesystem::path{HOME} / ".local" / "state" / "hypr" / "sessions";

    return {};
}

bool CSessionStore::isValidUTF8(std::string_view str) {
    size_t i = 0;
    while (i < str.size()) {
        const auto LEAD = sc<unsigned char>(str[i]);
        if (LEAD < 0x80) {
            ++i;
            continue;
        }

        size_t   len = 0;
        uint32_t cp  = 0;
        if ((LEAD & 0xE0) == 0xC0) {
            len = 2;
            cp  = LEAD & 0x1F;
        } else if ((LEAD & 0xF0) == 0xE0) {
            len = 3;
            cp  = LEAD & 0x0F;
        } else if ((LEAD & 0xF8) == 0xF0) {
            len = 4;
            cp  = LEAD & 0x07;
        } else
            return false;

        if (i + len > str.size())
            return false;

        for (size_t j = 1; j < len; ++j) {
            const auto CONT = sc<unsigned char>(str[i + j]);
            if ((CONT & 0xC0) != 0x80)
                return false;
            cp = (cp << 6) | (CONT & 0x3F);
        }

        // overlong forms, UTF-16 surrogates and code points past U+10FFFF
        if ((len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) || (len == 4 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
            return false;

        i += len;
    }

    return true;
}

bool CSessionStore::isValidID(std::string_view id) {
    return id.size() == 32 && std::ranges::all_of(id, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

std::string CSessionStore::generateID() {
    std::random_device rd;
    std::string        id;
    do {
        id.clear();
        for (int i = 0; i < 4; ++i) {
            id += std::format("{:08x}", rd());
        }
    } while (exists(id));

    return id;
}

std::filesystem::path CSessionStore::pathFor(const std::string& id) const {
    return m_dir / (id + ".json");
}

CSessionStore::SSession* CSessionStore::load(const std::string& id) {
    if (!isValidID(id))
        return nullptr;

    if (const auto IT = m_sessions.find(id); IT != m_sessions.end())
        return &IT->second;

    if (m_dir.empty())
        return nullptr;

    const auto      PATH = pathFor(id);
    std::error_code ec;
    if (!std::filesystem::exists(PATH, ec))
        return nullptr;

    std::ifstream     ifs(PATH);
    const std::string CONTENT{std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>()};

    SSessionFile      file;
    if (const auto ERR = glz::read<glz::opts{.error_on_unknown_keys = false}>(file, CONTENT); ERR) {
        LOG(Log::ERR, "xdg-session: ignoring unreadable session file {}: {}", PATH.string(), glz::format_error(ERR, CONTENT));
        return nullptr;
    }

    return &(m_sessions[id] = std::move(file.toplevels));
}

bool CSessionStore::exists(const std::string& id) {
    return load(id) != nullptr;
}

std::optional<SToplevelState> CSessionStore::get(const std::string& id, const std::string& name) {
    const auto SESSION = load(id);
    if (!SESSION)
        return std::nullopt;

    const auto IT = SESSION->find(name);
    if (IT == SESSION->end())
        return std::nullopt;

    return IT->second;
}

void CSessionStore::set(const std::string& id, const std::string& name, const SToplevelState& state) {
    if (!isValidID(id))
        return;

    auto session = load(id);
    if (!session)
        session = &m_sessions[id];

    if (const auto IT = session->find(name); IT != session->end() && IT->second == state)
        return;

    (*session)[name] = state;
    m_dirty.insert(id);
}

void CSessionStore::removeToplevel(const std::string& id, const std::string& name) {
    if (const auto SESSION = load(id); SESSION && SESSION->erase(name))
        m_dirty.insert(id);
}

void CSessionStore::rename(const std::string& id, const std::string& from, const std::string& to) {
    const auto SESSION = load(id);
    if (!SESSION || from == to)
        return;

    const auto IT = SESSION->find(from);
    if (IT == SESSION->end())
        return;

    (*SESSION)[to] = IT->second;
    SESSION->erase(IT);
    m_dirty.insert(id);
}

void CSessionStore::removeSession(const std::string& id) {
    if (!isValidID(id))
        return;

    m_sessions.erase(id);
    m_dirty.erase(id);

    if (m_dir.empty())
        return;

    std::error_code ec;
    std::filesystem::remove(pathFor(id), ec);
    if (ec)
        LOG(Log::ERR, "xdg-session: failed to remove session {}: {}", id, ec.message());
}

void CSessionStore::flush() {
    for (const auto& id : m_dirty) {
        if (const auto IT = m_sessions.find(id); IT != m_sessions.end())
            write(id, IT->second);
    }

    m_dirty.clear();
}

void CSessionStore::write(const std::string& id, const SSession& session) {
    if (m_dir.empty())
        return;

    const auto      PATH = pathFor(id);
    std::error_code ec;

    // nothing left to restore
    if (session.empty()) {
        std::filesystem::remove(PATH, ec);
        return;
    }

    std::filesystem::create_directories(m_dir, ec);
    if (ec) {
        LOG(Log::ERR, "xdg-session: failed to create {}: {}", m_dir.string(), ec.message());
        return;
    }

    const auto JSON = glz::write<glz::opts{.prettify = true}>(SSessionFile{.toplevels = session});
    if (!JSON) {
        LOG(Log::ERR, "xdg-session: failed to serialize session {}: {}", id, glz::format_error(JSON.error()));
        return;
    }

    auto tmp = PATH;
    tmp += ".tmp";

    std::ofstream ofs(tmp, std::ios::trunc);
    ofs << *JSON;
    ofs.close();

    // the data must be on disk before the rename, or a crash can leave an empty file in place of the old one
    Hyprutils::OS::CFileDescriptor fd{open(tmp.c_str(), O_RDONLY | O_CLOEXEC)};
    if (ofs.fail() || !fd.isValid() || fsync(fd.get()) != 0) {
        LOG(Log::ERR, "xdg-session: failed to write {}", tmp.string());
        std::filesystem::remove(tmp, ec);
        return;
    }

    std::filesystem::rename(tmp, PATH, ec);
    if (ec) {
        LOG(Log::ERR, "xdg-session: failed to replace {}: {}", PATH.string(), ec.message());
        std::filesystem::remove(tmp, ec);
    }
}
