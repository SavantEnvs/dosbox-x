// main() for upstream's gtest suites (upstream runs them via `dosbox-x -tests`; here they run alone).
#include <gtest/gtest.h>
int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
