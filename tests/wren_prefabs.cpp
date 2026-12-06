#include <fstream>
#include <iterator>
#include <memory>

#include <gtest/gtest.h>

#include "wren_prefabs.h"

namespace {

using Json = nlohmann::json;

std::string readFile(const char* path)
{
    std::ifstream file(path);
    return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

class WrenPrefabs : public testing::Test {
protected:
    void SetUp() override
    {
        m_worldSource = readFile("world.wren");
        ASSERT_FALSE(m_worldSource.empty());
        WrenConfiguration config;
        wrenInitConfiguration(&config);
        config.bindForeignMethodFn = bindWrenPrefabMethod;
        config.loadModuleFn = [](WrenVM*, const char* name) -> WrenLoadModuleResult {
            if (std::string_view(name) == "world")
                return { m_worldSource.c_str(), nullptr, nullptr };
            return {};
        };
        config.errorFn = [](WrenVM*, WrenErrorType, const char*, int, const char* message) { m_error = message; };
        m_vm.reset(wrenNewVM(&config));
        m_error.clear();
    }

    inline static std::string m_worldSource;
    inline static std::string m_error;
    std::unique_ptr<WrenVM, decltype(&wrenFreeVM)> m_vm{ nullptr, wrenFreeVM };
};

TEST_F(WrenPrefabs, LoadsTheGoblinDefinitionAndPreservesConfiguredArt)
{
    auto data = Json::parse(readFile("game.cfg"));
    const auto original = data;
    ASSERT_EQ(loadWrenPrefabs(m_vm.get(), "init", readFile("init.wren"), data), WREN_RESULT_SUCCESS) << m_error;
    const auto& goblin = data.at("mobs").at("Goblin Warrior");
    EXPECT_EQ(goblin.at("render"), original.at("mobs").at("Goblin Warrior").at("render"));
    const auto& tags = goblin.at("tags");
    EXPECT_EQ(tags.at("harmable"), "1d4+8");
    EXPECT_EQ(tags.at("stats").at("strength"), 8);
    EXPECT_EQ(tags.at("inventory").at(0).at("equipped"), true);
    EXPECT_EQ(tags.at("friendly").at(2), "Troll");
    EXPECT_EQ(data.at("mobs").at("Orc"), original.at("mobs").at("Orc"));
    EXPECT_EQ(wrenGetUserData(m_vm.get()), nullptr);
}

TEST_F(WrenPrefabs, AcceptsAnInlineAppearance)
{
    auto data = Json::object();
    ASSERT_EQ(loadWrenPrefabs(m_vm.get(), "init", R"(
import "world" for World
World.prefab("Scout", {
    "tags": {"harmable": 10},
    "render": {"texture": "textures/scout.png", "scale": 0.75, "animations": {"idle": {"rect": [[0, 16], [32, 48]]}}}
})
)", data), WREN_RESULT_SUCCESS) << m_error;
    const auto& scout = data.at("mobs").at("Scout");
    EXPECT_EQ(scout.at("tags").at("harmable"), 10);
    EXPECT_EQ(scout.at("render").at("scale"), 0.75);
    EXPECT_EQ(scout.at("render").at("animations").at("idle").at("rect").at(1).at(0), 32);
}

TEST_F(WrenPrefabs, RejectsDuplicateNamesWithoutPublishingPartialDefinitions)
{
    auto data = Json::object();
    EXPECT_EQ(loadWrenPrefabs(m_vm.get(), "init", R"(
import "world" for World
World.prefab("Scout", {"tags": {}, "render": {}})
World.prefab("Scout", {"tags": {}, "render": {}})
)", data), WREN_RESULT_RUNTIME_ERROR);
    EXPECT_TRUE(data.empty());
    EXPECT_EQ(wrenGetUserData(m_vm.get()), nullptr);
}

TEST_F(WrenPrefabs, RejectsACyclicDefinition)
{
    auto data = Json::object();
    EXPECT_EQ(loadWrenPrefabs(m_vm.get(), "init", R"(
import "world" for World
var Tags = {}
Tags["cycle"] = Tags
World.prefab("Scout", {"tags": Tags, "render": {}})
)", data), WREN_RESULT_RUNTIME_ERROR);
    EXPECT_TRUE(data.empty());
}

}
