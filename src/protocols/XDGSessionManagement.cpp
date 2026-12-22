#include "XDGSessionManagement.hpp"
#include "XDGShell.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../desktop/rule/windowRule/WindowRuleApplicator.hpp"
#include "../event/EventBus.hpp"
#include "../eventLoop/EventLoopManager.hpp"
#include "../eventLoop/EventLoopTimer.hpp"
#include "../fullscreen/FullscreenController.hpp"
#include "../layout/LayoutManager.hpp"
#include "../layout/supplementary/DragController.hpp"
#include "../layout/target/Target.hpp"
#include "../output/Monitor.hpp"
#include "../state/MonitorState.hpp"
#include "../workspace/HLWorkspace.hpp"

#include <format>

using namespace Desktop::Session;

// Current window management state. The floating box is only taken while the window floats unfullscreened,
// otherwise the previous one is kept so un-tiling restores it.
static std::optional<SToplevelState> captureState(PHLWINDOW w, const std::optional<SToplevelState>& previous) {
    const auto MONITOR = w ? w->m_monitor.lock() : nullptr;
    if (!w || !w->mapped() || !w->m_workspace || !MONITOR)
        return std::nullopt;

    auto       state  = previous.value_or(SToplevelState{});
    const auto FSMODE = Fullscreen::controller()->getFullscreenModes(w).internal;

    state.workspaceID   = w->m_workspace->numberedID().value_or(0);
    state.workspaceName = w->m_workspace->addressableName();
    state.monitor       = MONITOR->m_name;
    state.floating      = w->isFloating();
    state.fullscreen    = FSMODE == Fullscreen::FSMODE_FULLSCREEN;
    state.maximized     = FSMODE == Fullscreen::FSMODE_MAXIMIZED;
    state.pinned        = sc<bool>(w->m_state & Desktop::View::WINDOW_STATE_PINNED);

    if (state.floating && FSMODE == Fullscreen::FSMODE_NONE) {
        const auto BOX    = w->layoutTarget()->position();
        const auto ORIGIN = MONITOR->logicalBox().pos();
        state.x           = BOX.x - ORIGIN.x;
        state.y           = BOX.y - ORIGIN.y;
        state.w           = BOX.w;
        state.h           = BOX.h;
    }

    return state;
}

CXDGToplevelSessionResource::CXDGToplevelSessionResource(UP<CXdgToplevelSessionV1>&& resource, SP<CXDGSessionResource> session, SP<CXDGToplevelResource> toplevel,
                                                         std::string name) : m_session(session), m_toplevel(toplevel), m_name(std::move(name)), m_resource(std::move(resource)) {
    if UNLIKELY (!good())
        return;

    m_resource->setDestroy([this](CXdgToplevelSessionV1* r) { PROTO::xdgSession->destroyResource(this); });
    m_resource->setOnDestroy([this](CXdgToplevelSessionV1* r) { PROTO::xdgSession->destroyResource(this); });

    m_resource->setRename([this](CXdgToplevelSessionV1* r, const char* name) {
        if (m_inert || !m_session)
            return;

        const std::string NEWNAME = name;
        if (!CSessionStore::isValidUTF8(NEWNAME)) {
            r->error(XDG_SESSION_V1_ERROR_INVALID_NAME, "Toplevel name is not valid UTF-8");
            return;
        }

        if (NEWNAME == m_name)
            return;

        for (const auto& other : PROTO::xdgSession->m_toplevelSessions) {
            if (other.get() == this || other->m_inert || !other->m_toplevel || other->m_session != m_session || other->m_name != NEWNAME)
                continue;

            r->error(XDG_SESSION_V1_ERROR_NAME_IN_USE, "Toplevel name is already in use");
            return;
        }

        PROTO::xdgSession->m_store.rename(m_session->m_id, m_name, NEWNAME);
        m_name = NEWNAME;
        PROTO::xdgSession->scheduleFlush();
    });
}

bool CXDGToplevelSessionResource::good() {
    return m_resource->resource();
}

void CXDGToplevelSessionResource::makeInert() {
    m_inert = true;
    m_initialCommit.reset();
}

void CXDGToplevelSessionResource::restore(const SToplevelState& state) {
    const auto OWNER = m_toplevel ? m_toplevel->m_owner.lock() : nullptr;
    if (!OWNER)
        return;

    m_restore = state;

    // configures are sent from an idle callback, so this lands before the first xdg_toplevel.configure
    m_initialCommit = OWNER->m_events.commit.listen([this] {
        // m_restore is consumed by the first map, so this fires once
        const auto XDG = m_toplevel ? m_toplevel->m_owner.lock() : nullptr;
        if (!XDG || !XDG->m_initialCommit || !m_restore)
            return;

        m_resource->sendRestored();
    });
}

CXDGSessionResource::CXDGSessionResource(UP<CXdgSessionV1>&& resource, std::string id, xdgSessionManagerV1Reason reason, bool restored) :
    m_id(std::move(id)), m_reason(reason), m_resource(std::move(resource)) {
    if UNLIKELY (!good())
        return;

    if (restored)
        m_resource->sendRestored();
    else
        m_resource->sendCreated(m_id.c_str());

    m_resource->setDestroy([this](CXdgSessionV1* r) {
        // keep the stored state, stop updating it
        PROTO::xdgSession->snapshotSession(m_self.lock());
        PROTO::xdgSession->destroyResource(this);
    });
    m_resource->setOnDestroy([this](CXdgSessionV1* r) {
        PROTO::xdgSession->snapshotSession(m_self.lock());
        PROTO::xdgSession->destroyResource(this);
    });

    m_resource->setRemove([this](CXdgSessionV1* r) {
        // a replaced session no longer owns the stored data
        if (!m_inert)
            PROTO::xdgSession->m_store.removeSession(m_id);
        PROTO::xdgSession->destroyResource(this);
    });

    m_resource->setAddToplevel([this](CXdgSessionV1* r, uint32_t id, wl_resource* toplevel, const char* name) { addToplevel(r, id, toplevel, name, false); });
    m_resource->setRestoreToplevel([this](CXdgSessionV1* r, uint32_t id, wl_resource* toplevel, const char* name) { addToplevel(r, id, toplevel, name, true); });

    m_resource->setRemoveToplevel([this](CXdgSessionV1* r, const char* name) {
        if (m_inert)
            return;

        for (const auto& tl : PROTO::xdgSession->m_toplevelSessions) {
            if (tl->m_session == m_self && tl->m_name == name)
                tl->makeInert();
        }

        PROTO::xdgSession->m_store.removeToplevel(m_id, name);
        PROTO::xdgSession->scheduleFlush();
    });
}

void CXDGSessionResource::addToplevel(CXdgSessionV1* r, uint32_t id, wl_resource* toplevel, const char* name, bool restore) {
    const auto  TOPLEVEL = CXDGToplevelResource::fromResource(toplevel);
    const auto  PROTOCOL = PROTO::xdgSession.get();
    std::string NAME     = name;

    if (!TOPLEVEL) {
        r->error(-1, "Invalid toplevel handle");
        return;
    }

    if (!CSessionStore::isValidUTF8(NAME)) {
        r->error(XDG_SESSION_V1_ERROR_INVALID_NAME, "Toplevel name is not valid UTF-8");
        return;
    }

    // inert handles (removed, replaced or destroyed sessions) no longer hold their toplevel or name
    for (const auto& other : PROTOCOL->m_toplevelSessions) {
        if (other->m_inert || !other->m_toplevel)
            continue;

        if (other->m_toplevel == TOPLEVEL) {
            r->error(XDG_SESSION_V1_ERROR_ALREADY_ADDED, "Toplevel was already added to a session");
            return;
        }

        if (other->m_session == m_self && other->m_name == NAME) {
            r->error(XDG_SESSION_V1_ERROR_NAME_IN_USE, "Toplevel name is already in use");
            return;
        }
    }

    if (restore && (!TOPLEVEL->m_owner || !TOPLEVEL->m_owner->m_initialCommit || TOPLEVEL->m_owner->m_mapped)) {
        r->error(XDG_SESSION_V1_ERROR_ALREADY_MAPPED, "Toplevel was already committed before restore_toplevel");
        return;
    }

    const auto RESOURCE = PROTOCOL->m_toplevelSessions.emplace_back(
        makeShared<CXDGToplevelSessionResource>(makeUnique<CXdgToplevelSessionV1>(r->client(), r->version(), id), m_self.lock(), TOPLEVEL, NAME));

    if UNLIKELY (!RESOURCE->good()) {
        r->noMemory();
        PROTOCOL->m_toplevelSessions.pop_back();
        return;
    }

    if (m_inert) {
        RESOURCE->makeInert();
        return;
    }

    if (!restore) {
        // add_toplevel starts from an empty state
        PROTOCOL->m_store.removeToplevel(m_id, NAME);
        PROTOCOL->scheduleFlush();
        return;
    }

    // an unknown name makes restore_toplevel behave like add_toplevel, without a restored event
    if (const auto STATE = PROTOCOL->m_store.get(m_id, NAME); STATE)
        RESOURCE->restore(*STATE);
}

bool CXDGSessionResource::good() {
    return m_resource->resource();
}

wl_client* CXDGSessionResource::client() {
    return m_resource->client();
}

void CXDGSessionResource::replace() {
    PROTO::xdgSession->snapshotSession(m_self.lock());

    for (const auto& tl : PROTO::xdgSession->m_toplevelSessions) {
        if (tl->m_session == m_self)
            tl->makeInert();
    }

    m_resource->sendReplaced();
    m_inert = true;
}

CXDGSessionManagerResource::CXDGSessionManagerResource(UP<CXdgSessionManagerV1>&& resource) : m_resource(std::move(resource)) {
    if UNLIKELY (!good())
        return;

    m_resource->setDestroy([this](CXdgSessionManagerV1* r) { PROTO::xdgSession->destroyResource(this); });
    m_resource->setOnDestroy([this](CXdgSessionManagerV1* r) { PROTO::xdgSession->destroyResource(this); });

    m_resource->setGetSession([](CXdgSessionManagerV1* r, uint32_t id, xdgSessionManagerV1Reason reason, const char* sessionID) {
        const auto PROTOCOL = PROTO::xdgSession.get();

        if (reason != XDG_SESSION_MANAGER_V1_REASON_LAUNCH && reason != XDG_SESSION_MANAGER_V1_REASON_RECOVER && reason != XDG_SESSION_MANAGER_V1_REASON_SESSION_RESTORE) {
            r->error(XDG_SESSION_MANAGER_V1_ERROR_INVALID_REASON, "Invalid reason");
            return;
        }

        std::string sid = sessionID ? sessionID : "";
        if (!CSessionStore::isValidUTF8(sid)) {
            r->error(XDG_SESSION_MANAGER_V1_ERROR_INVALID_SESSION_ID, "Session id is not valid UTF-8");
            return;
        }

        bool restored = false;
        if (!sid.empty()) {
            for (const auto& s : PROTOCOL->m_sessions) {
                if (s->m_inert || s->m_id != sid)
                    continue;

                if (s->client() == r->client()) {
                    r->error(XDG_SESSION_MANAGER_V1_ERROR_IN_USE, "Session is already in use by this client");
                    return;
                }

                s->replace();
                restored = true;
            }

            restored = restored || PROTOCOL->m_store.exists(sid);
        }

        // an unknown id is treated like NULL
        if (!restored)
            sid = PROTOCOL->m_store.generateID();

        const auto RESOURCE = PROTOCOL->m_sessions.emplace_back(makeShared<CXDGSessionResource>(makeUnique<CXdgSessionV1>(r->client(), r->version(), id), sid, reason, restored));

        if UNLIKELY (!RESOURCE->good()) {
            r->noMemory();
            PROTOCOL->m_sessions.pop_back();
            return;
        }

        RESOURCE->m_self = RESOURCE;
    });
}

bool CXDGSessionManagerResource::good() {
    return m_resource->resource();
}

CXDGSessionManagementProtocol::CXDGSessionManagementProtocol(const wl_interface* iface, const int& ver, const std::string& name) :
    IWaylandProtocol(iface, ver, name), m_store(CSessionStore::defaultDir()) {
    // the restore was consumed by the first map
    m_listeners.emplace_back(Event::bus()->m_events.window.openLate.listen([this](PHLWINDOW w) {
        if (const auto TL = toplevelSessionFor(w)) {
            TL->m_restore.reset();
            snapshot(TL);
        }
    }));

    // the window is still mapped here, capture its final state
    m_listeners.emplace_back(Event::bus()->m_events.window.close.listen([this](PHLWINDOW w) {
        if (const auto TL = toplevelSessionFor(w))
            snapshot(TL);
    }));

    m_listeners.emplace_back(Event::bus()->m_events.window.moveToWorkspace.listen([this](PHLWINDOW, PHLWORKSPACE) { scheduleFlush(); }));
    m_listeners.emplace_back(Event::bus()->m_events.window.fullscreen.listen([this](PHLWINDOW) { scheduleFlush(); }));
    m_listeners.emplace_back(Event::bus()->m_events.window.floating.listen([this](PHLWINDOW) { scheduleFlush(); }));
    m_listeners.emplace_back(Event::bus()->m_events.window.pin.listen([this](PHLWINDOW) { scheduleFlush(); }));
    m_listeners.emplace_back(Layout::mgr()->dragController()->m_events.ended.listen([this] { scheduleFlush(); }));

    m_listeners.emplace_back(Event::bus()->m_events.exit.listen([this] {
        for (const auto& tl : m_toplevelSessions) {
            snapshot(tl);
        }

        m_store.flush();
        // teardown unmaps windows in odd states, don't record that
        m_exiting = true;
    }));
}

CXDGSessionManagementProtocol::~CXDGSessionManagementProtocol() {
    if (m_flushTimer)
        m_flushTimer->cancel();

    m_store.flush();
}

void CXDGSessionManagementProtocol::bindManager(wl_client* client, void* data, uint32_t ver, uint32_t id) {
    const auto RESOURCE = m_managers.emplace_back(makeUnique<CXDGSessionManagerResource>(makeUnique<CXdgSessionManagerV1>(client, ver, id))).get();

    if UNLIKELY (!RESOURCE->good()) {
        wl_client_post_no_memory(client);
        m_managers.pop_back();
        return;
    }
}

void CXDGSessionManagementProtocol::destroyResource(CXDGSessionManagerResource* res) {
    std::erase_if(m_managers, [&](const auto& other) { return other.get() == res; });
}

void CXDGSessionManagementProtocol::destroyResource(CXDGSessionResource* res) {
    for (const auto& tl : m_toplevelSessions) {
        if (tl->m_session.get() == res)
            tl->makeInert();
    }

    std::erase_if(m_sessions, [&](const auto& other) { return other.get() == res; });
    scheduleFlush();
}

void CXDGSessionManagementProtocol::destroyResource(CXDGToplevelSessionResource* res) {
    // destroying the handle keeps the state as it is now
    for (const auto& tl : m_toplevelSessions) {
        if (tl.get() == res)
            snapshot(tl);
    }

    std::erase_if(m_toplevelSessions, [&](const auto& other) { return other.get() == res; });
    scheduleFlush();
}

SP<CXDGToplevelSessionResource> CXDGSessionManagementProtocol::toplevelSessionFor(PHLWINDOW window) {
    if (!window)
        return nullptr;

    for (const auto& tl : m_toplevelSessions) {
        if (!tl->m_inert && tl->m_toplevel && tl->m_toplevel->m_window.lock() == window)
            return tl;
    }

    return nullptr;
}

void CXDGSessionManagementProtocol::snapshot(const SP<CXDGToplevelSessionResource>& tl) {
    if (m_exiting || !tl || tl->m_inert || !tl->m_session || !tl->m_toplevel || tl->m_restore)
        return;

    const auto ID    = tl->m_session->m_id;
    const auto STATE = captureState(tl->m_toplevel->m_window.lock(), m_store.get(ID, tl->m_name));
    if (!STATE)
        return;

    m_store.set(ID, tl->m_name, *STATE);
    scheduleFlush();
}

void CXDGSessionManagementProtocol::snapshotSession(const SP<CXDGSessionResource>& session) {
    if (!session || session->m_inert)
        return;

    for (const auto& tl : m_toplevelSessions) {
        if (tl->m_session == session)
            snapshot(tl);
    }
}

void CXDGSessionManagementProtocol::scheduleFlush() {
    if (m_exiting)
        return;

    if (!m_flushTimer) {
        m_flushTimer = makeShared<EventLoop::CEventLoopTimer>(
            std::nullopt,
            [this](SP<EventLoop::CEventLoopTimer>, void*) {
                // also picks up changes without an event, like keyboard moves of floating windows
                for (const auto& tl : m_toplevelSessions) {
                    snapshot(tl);
                }

                m_store.flush();
            },
            nullptr);
        EventLoop::mgr()->addTimer(m_flushTimer);
    }

    // shortcut: a fixed 1s debounce, writes at most once a second while windows change
    if (!m_flushTimer->armed())
        m_flushTimer->updateTimeout(std::chrono::seconds(1));
}

void CXDGSessionManagementProtocol::applyRestore(PHLWINDOW window) {
    const auto TL = toplevelSessionFor(window);
    if (!TL || !TL->m_restore)
        return;

    const auto& STATE = *TL->m_restore;
    auto&       rules = window->m_ruleApplicator->static_;

    // launch: open on the active workspace with the restored size and state; recover / session_restore also put it back in place
    if (TL->m_session && TL->m_session->m_reason != XDG_SESSION_MANAGER_V1_REASON_LAUNCH) {
        if (!STATE.monitor.empty() && State::monitorState()->query().name(STATE.monitor).run())
            rules.monitor = STATE.monitor + " silent";

        if (const auto WORKSPACE = STATE.workspaceRuleString(); !WORKSPACE.empty())
            rules.workspace = WORKSPACE + " silent";
    }

    rules.floating   = STATE.floating;
    rules.pin        = STATE.pinned;
    rules.fullscreen = STATE.fullscreen;
    rules.maximize   = STATE.maximized;

    if (STATE.floating && STATE.w > 0 && STATE.h > 0) {
        rules.size     = Math::SExpressionVec2{.x = std::format("{}", STATE.w), .y = std::format("{}", STATE.h)};
        rules.position = Math::SExpressionVec2{.x = std::format("{}", STATE.x), .y = std::format("{}", STATE.y)};
        rules.center.reset();
    }
}
