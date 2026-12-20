#include <layout/algorithm/Algorithm.hpp>
#include <layout/algorithm/FloatingAlgorithm.hpp>
#include <layout/algorithm/TiledAlgorithm.hpp>
#include <layout/space/Space.hpp>
#include <workspace/HLWorkspace.hpp>

#include <gtest/gtest.h>

using namespace Layout;

class CSpaceTestWorkspace : public Workspace::CHLWorkspace {
  public:
    explicit CSpaceTestWorkspace(PHLMONITOR monitor) : CHLWorkspace(Workspace::SWorkspaceNumberedID{91}, monitor, "Space test", "91", Workspace::eWorkspaceType::NORMAL) {
        ;
    }
};

class CCountingTiledAlgorithm : public ITiledAlgorithm {
  public:
    explicit CCountingTiledAlgorithm(int& counter) : m_counter(counter) {
        ;
    }

    void newTarget(SP<ITarget>) override {
        ;
    }
    void movedTarget(SP<ITarget>, std::optional<Vector2D>) override {
        ;
    }
    void removeTarget(SP<ITarget>) override {
        ;
    }
    void resizeTarget(const Vector2D&, SP<ITarget>, eRectCorner) override {
        ;
    }
    void recalculate(eRecalculateReason) override {
        ++m_counter;
    }
    void swapTargets(SP<ITarget>, SP<ITarget>) override {
        ;
    }
    void moveTargetInDirection(SP<ITarget>, Math::eDirection, bool) override {
        ;
    }
    SP<ITarget> getNextCandidate(SP<ITarget>) override {
        return nullptr;
    }

  private:
    int& m_counter;
};

class CCountingFloatingAlgorithm : public IFloatingAlgorithm {
  public:
    explicit CCountingFloatingAlgorithm(int& counter) : m_counter(counter) {
        ;
    }

    void newTarget(SP<ITarget>) override {
        ;
    }
    void movedTarget(SP<ITarget>, std::optional<Vector2D>) override {
        ;
    }
    void removeTarget(SP<ITarget>) override {
        ;
    }
    void resizeTarget(const Vector2D&, SP<ITarget>, eRectCorner) override {
        ;
    }
    void recalculate(eRecalculateReason) override {
        ++m_counter;
    }
    void swapTargets(SP<ITarget>, SP<ITarget>) override {
        ;
    }
    void moveTargetInDirection(SP<ITarget>, Math::eDirection, bool) override {
        ;
    }
    void moveTarget(const Vector2D&, SP<ITarget>) override {
        ;
    }
    void setTargetGeom(const CBox&, SP<ITarget>) override {
        ;
    }

  private:
    int& m_counter;
};

TEST(Space, SkipsRecalculateWhenWorkspaceHasNoMonitor) {
    int  tiledCalls    = 0;
    int  floatingCalls = 0;

    auto ws    = makeShared<CSpaceTestWorkspace>(nullptr);
    auto space = CSpace::create(ws);
    auto algo  = CAlgorithm::create(makeUnique<CCountingTiledAlgorithm>(tiledCalls), makeUnique<CCountingFloatingAlgorithm>(floatingCalls), space);
    space->setAlgorithmProvider(algo);

    space->recalculate(RECALCULATE_REASON_TOGGLE_DEFAULT_HANDLED_FULLSCREEN);
    EXPECT_EQ(tiledCalls, 0);
    EXPECT_EQ(floatingCalls, 0);
}

TEST(Space, RunsRecalculateWhenParentWorkspaceIsNull) {
    int  tiledCalls    = 0;
    int  floatingCalls = 0;

    auto space = CSpace::create(nullptr);
    auto algo  = CAlgorithm::create(makeUnique<CCountingTiledAlgorithm>(tiledCalls), makeUnique<CCountingFloatingAlgorithm>(floatingCalls), space);
    space->setAlgorithmProvider(algo);

    space->recalculate(RECALCULATE_REASON_TOGGLE_DEFAULT_HANDLED_FULLSCREEN);
    EXPECT_EQ(tiledCalls, 1);
    EXPECT_EQ(floatingCalls, 1);
}
