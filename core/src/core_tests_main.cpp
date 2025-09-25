#include <spdlog/spdlog.h>
#include <gtest/gtest.h>

int main(int argc, char* argv[])
{
    spdlog::info("Running tests.");
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
