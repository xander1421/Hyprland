#include <config/shared/monitor/MonitorRule.hpp>

#include <gtest/gtest.h>

using namespace Config;

TEST(MonitorRule, sdrEotfChangeIsASoftMismatch) {
    CMonitorRule rule, other;
    EXPECT_EQ(rule.compare(other), COMPARISON_FULL_MATCH);

    other.m_sdrEotf = NTransferFunction::TF_GAMMA22;
    EXPECT_EQ(rule.compare(other), COMPARISON_SOFT_MISMATCH);
}

TEST(MonitorRule, vrrChangeIsASoftMismatch) {
    CMonitorRule rule, other;
    EXPECT_EQ(rule.compare(other), COMPARISON_FULL_MATCH);

    other.m_vrr = 1;
    EXPECT_EQ(rule.compare(other), COMPARISON_SOFT_MISMATCH);

    rule.m_vrr = 1;
    EXPECT_EQ(rule.compare(other), COMPARISON_FULL_MATCH);

    other.m_vrr = 0;
    EXPECT_EQ(rule.compare(other), COMPARISON_SOFT_MISMATCH);

    other.m_vrr = 2;
    EXPECT_EQ(rule.compare(other), COMPARISON_SOFT_MISMATCH);

    other.m_vrr.reset();
    EXPECT_EQ(rule.compare(other), COMPARISON_SOFT_MISMATCH);

    other.m_refreshRate = 120.F;
    EXPECT_EQ(rule.compare(other), COMPARISON_NO_MATCH);
}
