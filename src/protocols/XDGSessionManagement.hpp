#pragma once

#include <optional>
#include <string>
#include <vector>
#include "WaylandProtocol.hpp"
#include "xdg-session-management-v1.hpp"
#include "../desktop/DesktopTypes.hpp"
#include "../desktop/session/SessionStore.hpp"
#include "../helpers/signal/Signal.hpp"

class CXDGToplevelResource;
class CXDGSessionResource;
namespace EventLoop {
    class CEventLoopTimer;
}

class CXDGToplevelSessionResource {
  public:
    CXDGToplevelSessionResource(UP<CXdgToplevelSessionV1>&& resource, SP<CXDGSessionResource> session, SP<CXDGToplevelResource> toplevel, std::string name);

    bool good();
    // stops tracking the toplevel; the object stays alive until the client destroys it
    void makeInert();
    // arms restoring: the restored event goes out on the initial commit, the state is applied when the window maps
    void                                            restore(const Desktop::Session::SToplevelState& state);

    WP<CXDGSessionResource>                         m_session;
    WP<CXDGToplevelResource>                        m_toplevel;
    std::string                                     m_name;
    bool                                            m_inert = false;
    std::optional<Desktop::Session::SToplevelState> m_restore;

  private:
    UP<CXdgToplevelSessionV1> m_resource;
    CHyprSignalListener       m_initialCommit;
};

class CXDGSessionResource {
  public:
    // sends created (with the id) or restored right away
    CXDGSessionResource(UP<CXdgSessionV1>&& resource, std::string id, xdgSessionManagerV1Reason reason, bool restored);

    bool       good();
    wl_client* client();
    // another client took the session over
    void                      replace();

    std::string               m_id;
    xdgSessionManagerV1Reason m_reason = XDG_SESSION_MANAGER_V1_REASON_LAUNCH;
    bool                      m_inert  = false;
    WP<CXDGSessionResource>   m_self;

  private:
    UP<CXdgSessionV1> m_resource;

    void              addToplevel(CXdgSessionV1* r, uint32_t id, wl_resource* toplevel, const char* name, bool restore);
};

class CXDGSessionManagerResource {
  public:
    CXDGSessionManagerResource(UP<CXdgSessionManagerV1>&& resource);

    bool good();

  private:
    UP<CXdgSessionManagerV1> m_resource;
};

class CXDGSessionManagementProtocol : public IWaylandProtocol {
  public:
    CXDGSessionManagementProtocol(const wl_interface* iface, const int& ver, const std::string& name);
    virtual ~CXDGSessionManagementProtocol();

    virtual void bindManager(wl_client* client, void* data, uint32_t ver, uint32_t id);

    // overlays restored session state on the window's static rules, until the window's first map completes
    void applyRestore(PHLWINDOW window);

  private:
    void                                         destroyResource(CXDGSessionManagerResource* res);
    void                                         destroyResource(CXDGSessionResource* res);
    void                                         destroyResource(CXDGToplevelSessionResource* res);

    SP<CXDGToplevelSessionResource>              toplevelSessionFor(PHLWINDOW window);
    void                                         snapshot(const SP<CXDGToplevelSessionResource>& tl);
    void                                         snapshotSession(const SP<CXDGSessionResource>& session);
    void                                         scheduleFlush();

    Desktop::Session::CSessionStore              m_store;
    SP<EventLoop::CEventLoopTimer>               m_flushTimer;
    bool                                         m_exiting = false;
    std::vector<CHyprSignalListener>             m_listeners;

    std::vector<UP<CXDGSessionManagerResource>>  m_managers;
    std::vector<SP<CXDGSessionResource>>         m_sessions;
    std::vector<SP<CXDGToplevelSessionResource>> m_toplevelSessions;

    friend class CXDGSessionManagerResource;
    friend class CXDGSessionResource;
    friend class CXDGToplevelSessionResource;
};

namespace PROTO {
    inline UP<CXDGSessionManagementProtocol> xdgSession;
};
