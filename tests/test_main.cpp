#include <QCoreApplication>

#include <gtest/gtest.h>

// GTest's default main is replaced so that socket- and event-loop-based
// tests (QTest::qWaitFor) run under a live QCoreApplication. Pure logic
// tests don't notice the difference.
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
