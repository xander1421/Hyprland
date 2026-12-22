#include <desktop/session/SessionStore.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <format>
#include <fstream>
#include <random>

using namespace Desktop::Session;

class SessionStoreTest : public ::testing::Test {
  protected:
    void SetUp() override {
        m_dir = std::filesystem::temp_directory_path() / std::format("hypr-session-test-{:08x}", std::random_device{}());
    }

    void TearDown() override {
        std::error_code ec;
        std::filesystem::remove_all(m_dir, ec);
    }

    std::filesystem::path m_dir;
};

static SToplevelState sampleState() {
    return SToplevelState{
        .workspaceID   = 3,
        .workspaceName = "3",
        .monitor       = "DP-1",
        .floating      = true,
        .x             = 10.5,
        .y             = 20,
        .w             = 800,
        .h             = 600,
        .fullscreen    = false,
        .maximized     = true,
        .pinned        = true,
    };
}

TEST(SessionStore, ValidUTF8) {
    EXPECT_TRUE(CSessionStore::isValidUTF8(""));
    EXPECT_TRUE(CSessionStore::isValidUTF8("main-window"));
    EXPECT_TRUE(CSessionStore::isValidUTF8("caf\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80"));
}

TEST(SessionStore, InvalidUTF8) {
    EXPECT_FALSE(CSessionStore::isValidUTF8("\xff"));
    EXPECT_FALSE(CSessionStore::isValidUTF8("\xc3"));             // truncated
    EXPECT_FALSE(CSessionStore::isValidUTF8("\xc3\x28"));         // bad continuation
    EXPECT_FALSE(CSessionStore::isValidUTF8("\xc0\xaf"));         // overlong
    EXPECT_FALSE(CSessionStore::isValidUTF8("\xed\xa0\x80"));     // surrogate
    EXPECT_FALSE(CSessionStore::isValidUTF8("\xf4\x90\x80\x80")); // past U+10FFFF
}

TEST(SessionStore, GeneratedIDsAreValidAndUnique) {
    CSessionStore store({});

    const auto    A = store.generateID();
    const auto    B = store.generateID();

    EXPECT_TRUE(CSessionStore::isValidID(A));
    EXPECT_TRUE(CSessionStore::isValidID(B));
    EXPECT_NE(A, B);
}

TEST(SessionStore, RejectsForeignIDs) {
    EXPECT_FALSE(CSessionStore::isValidID(""));
    EXPECT_FALSE(CSessionStore::isValidID("../../../../etc/passwd"));
    EXPECT_FALSE(CSessionStore::isValidID("0123456789ABCDEF0123456789abcdef"));
    EXPECT_FALSE(CSessionStore::isValidID("0123456789abcdef0123456789abcde"));
    EXPECT_TRUE(CSessionStore::isValidID("0123456789abcdef0123456789abcdef"));
}

TEST(SessionStore, WorkspaceRuleString) {
    SToplevelState state;
    EXPECT_EQ(state.workspaceRuleString(), "");

    state.workspaceID   = 4;
    state.workspaceName = "4";
    EXPECT_EQ(state.workspaceRuleString(), "4");

    state.workspaceID   = 0;
    state.workspaceName = "mail";
    EXPECT_EQ(state.workspaceRuleString(), "name:mail");

    state.workspaceName = "special:scratch";
    EXPECT_EQ(state.workspaceRuleString(), "special:scratch");
}

TEST(SessionStore, InMemoryWithoutDir) {
    CSessionStore store({});
    const auto    ID = store.generateID();

    EXPECT_FALSE(store.exists(ID));
    store.set(ID, "main", sampleState());
    store.flush();

    EXPECT_TRUE(store.exists(ID));
    EXPECT_EQ(store.get(ID, "main"), sampleState());
}

TEST_F(SessionStoreTest, RoundTripsThroughDisk) {
    std::string id;
    {
        CSessionStore store(m_dir);
        id = store.generateID();
        store.set(id, "main", sampleState());
        store.set(id, "second", SToplevelState{.workspaceName = "special:scratch", .monitor = "HDMI-A-1"});
        store.flush();
    }

    EXPECT_TRUE(std::filesystem::exists(m_dir / (id + ".json")));
    EXPECT_FALSE(std::filesystem::exists(m_dir / (id + ".json.tmp")));

    CSessionStore store(m_dir);
    EXPECT_TRUE(store.exists(id));
    EXPECT_EQ(store.get(id, "main"), sampleState());
    EXPECT_EQ(store.get(id, "second")->workspaceRuleString(), "special:scratch");
    EXPECT_EQ(store.get(id, "missing"), std::nullopt);
}

TEST_F(SessionStoreTest, UnknownSessionDoesNotExist) {
    CSessionStore store(m_dir);
    EXPECT_FALSE(store.exists("0123456789abcdef0123456789abcdef"));
    EXPECT_EQ(store.get("0123456789abcdef0123456789abcdef", "main"), std::nullopt);
}

TEST_F(SessionStoreTest, CorruptFileIsIgnored) {
    const std::string ID = "00000000000000000000000000000001";
    std::filesystem::create_directories(m_dir);
    std::ofstream(m_dir / (ID + ".json")) << "{ this is not json";

    CSessionStore store(m_dir);
    EXPECT_FALSE(store.exists(ID));
    EXPECT_EQ(store.get(ID, "main"), std::nullopt);

    // writing over a corrupt file recovers it
    store.set(ID, "main", sampleState());
    store.flush();

    CSessionStore reread(m_dir);
    EXPECT_EQ(reread.get(ID, "main"), sampleState());
}

TEST_F(SessionStoreTest, WrongTypesAreIgnored) {
    const std::string ID = "00000000000000000000000000000002";
    std::filesystem::create_directories(m_dir);
    std::ofstream(m_dir / (ID + ".json")) << R"({"version":1,"toplevels":{"main":{"floating":"yes"}}})";

    CSessionStore store(m_dir);
    EXPECT_FALSE(store.exists(ID));
}

TEST_F(SessionStoreTest, UnknownKeysAreTolerated) {
    const std::string ID = "00000000000000000000000000000003";
    std::filesystem::create_directories(m_dir);
    std::ofstream(m_dir / (ID + ".json")) << R"({"version":2,"future":true,"toplevels":{"main":{"monitor":"DP-2","newField":1}}})";

    CSessionStore store(m_dir);
    ASSERT_TRUE(store.get(ID, "main"));
    EXPECT_EQ(store.get(ID, "main")->monitor, "DP-2");
}

TEST_F(SessionStoreTest, ForeignIDNeverTouchesDisk) {
    std::filesystem::create_directories(m_dir);
    std::ofstream(m_dir / "evil.json") << R"({"toplevels":{"main":{}}})";

    CSessionStore store(m_dir);
    EXPECT_FALSE(store.exists("evil"));
    store.set("evil", "main", sampleState());
    store.removeSession("evil");
    store.flush();

    EXPECT_TRUE(std::filesystem::exists(m_dir / "evil.json"));
}

TEST_F(SessionStoreTest, RemoveToplevelAndRename) {
    CSessionStore store(m_dir);
    const auto    ID = store.generateID();

    store.set(ID, "a", sampleState());
    store.set(ID, "b", SToplevelState{.monitor = "DP-2"});
    store.rename(ID, "a", "c");
    store.removeToplevel(ID, "b");
    store.flush();

    CSessionStore reread(m_dir);
    EXPECT_EQ(reread.get(ID, "a"), std::nullopt);
    EXPECT_EQ(reread.get(ID, "b"), std::nullopt);
    EXPECT_EQ(reread.get(ID, "c"), sampleState());
}

TEST_F(SessionStoreTest, EmptySessionLeavesNoFile) {
    CSessionStore store(m_dir);
    const auto    ID = store.generateID();

    store.set(ID, "a", sampleState());
    store.flush();
    ASSERT_TRUE(std::filesystem::exists(m_dir / (ID + ".json")));

    store.removeToplevel(ID, "a");
    store.flush();
    EXPECT_FALSE(std::filesystem::exists(m_dir / (ID + ".json")));
}

TEST_F(SessionStoreTest, RemoveSessionDeletesData) {
    CSessionStore store(m_dir);
    const auto    ID = store.generateID();

    store.set(ID, "a", sampleState());
    store.flush();
    store.removeSession(ID);

    EXPECT_FALSE(std::filesystem::exists(m_dir / (ID + ".json")));
    EXPECT_FALSE(store.exists(ID));
    EXPECT_FALSE(CSessionStore(m_dir).exists(ID));
}

TEST(SessionStore, DefaultDirFollowsXDGStateHome) {
    const auto OLDSTATE = getenv("XDG_STATE_HOME") ? std::optional<std::string>{getenv("XDG_STATE_HOME")} : std::nullopt;
    const auto OLDHOME  = getenv("HOME") ? std::optional<std::string>{getenv("HOME")} : std::nullopt;

    setenv("HOME", "/home/someone", 1);
    setenv("XDG_STATE_HOME", "/state", 1);
    EXPECT_EQ(CSessionStore::defaultDir(), std::filesystem::path{"/state/hypr/sessions"});

    // relative values are invalid per the basedir spec
    setenv("XDG_STATE_HOME", "relative", 1);
    EXPECT_EQ(CSessionStore::defaultDir(), std::filesystem::path{"/home/someone/.local/state/hypr/sessions"});

    unsetenv("XDG_STATE_HOME");
    EXPECT_EQ(CSessionStore::defaultDir(), std::filesystem::path{"/home/someone/.local/state/hypr/sessions"});

    if (OLDSTATE)
        setenv("XDG_STATE_HOME", OLDSTATE->c_str(), 1);
    if (OLDHOME)
        setenv("HOME", OLDHOME->c_str(), 1);
    else
        unsetenv("HOME");
}
