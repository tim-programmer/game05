#include "wren_prefabs.h"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using Json = nlohmann::json;

std::string readString(WrenVM* vm, int slot)
{
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_STRING)
        throw std::runtime_error("Prefab names and map keys must be strings.");
    int length;
    const auto* bytes = wrenGetSlotBytes(vm, slot, &length);
    return std::string(bytes, length);
}

Json readPrefabValue(WrenVM* vm, int slot, int depth = 0)
{
    if (depth > 32)
        throw std::runtime_error("Prefab definition is nested too deeply.");

    switch (wrenGetSlotType(vm, slot)) {
    case WREN_TYPE_NULL:
        return nullptr;
    case WREN_TYPE_BOOL:
        return wrenGetSlotBool(vm, slot);
    case WREN_TYPE_STRING:
        return readString(vm, slot);
    case WREN_TYPE_NUM: {
        const double number = wrenGetSlotDouble(vm, slot);
        if (!std::isfinite(number))
            throw std::runtime_error("Prefab numbers must be finite.");
        if (std::trunc(number) != number)
            return number;
        if (number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max())
            throw std::runtime_error("Prefab integer is out of range.");
        return static_cast<int>(number);
    }
    case WREN_TYPE_LIST: {
        // world.wren encodes collections as [isMap, entries]. Map entries are
        // pairs because the Wren C API can look up a key but cannot enumerate them.
        const int entries = slot + 1;
        const int entry = slot + 2;
        const int value = slot + 3;
        wrenEnsureSlots(vm, value + 1);
        if (wrenGetListCount(vm, slot) != 2)
            throw std::runtime_error("Invalid prefab collection.");
        wrenGetListElement(vm, slot, 0, entry);
        if (wrenGetSlotType(vm, entry) != WREN_TYPE_BOOL)
            throw std::runtime_error("Invalid prefab collection type.");
        const bool isMap = wrenGetSlotBool(vm, entry);
        wrenGetListElement(vm, slot, 1, entries);
        if (wrenGetSlotType(vm, entries) != WREN_TYPE_LIST)
            throw std::runtime_error("Invalid prefab collection entries.");

        auto result = isMap ? Json::object() : Json::array();
        const int count = wrenGetListCount(vm, entries);
        for (int index = 0; index < count; ++index) {
            wrenGetListElement(vm, entries, index, entry);
            if (!isMap) {
                result.push_back(readPrefabValue(vm, entry, depth + 1));
                continue;
            }
            if (wrenGetSlotType(vm, entry) != WREN_TYPE_LIST || wrenGetListCount(vm, entry) != 2)
                throw std::runtime_error("Invalid prefab map entry.");
            wrenGetListElement(vm, entry, 0, value);
            const auto key = readString(vm, value);
            wrenGetListElement(vm, entry, 1, value);
            result[key] = readPrefabValue(vm, value, depth + 1);
        }
        return result;
    }
    default:
        throw std::runtime_error("Prefab fields must contain numbers, strings, booleans, null, lists or maps.");
    }
}

void definePrefab(WrenVM* vm)
{
    try {
        auto* definitions = static_cast<Json*>(wrenGetUserData(vm));
        if (!definitions)
            throw std::runtime_error("World.prefab is available only during game initialization.");
        const auto name = readString(vm, 1);
        if (name.empty() || name.find('\0') != std::string::npos)
            throw std::runtime_error("Prefab name must be a nonempty string without null bytes.");
        if (definitions->contains(name))
            throw std::runtime_error("Wren prefab already defined: " + name);

        auto definition = readPrefabValue(vm, 2);
        if (!definition.is_object() || !definition.contains("tags") || !definition["tags"].is_object())
            throw std::runtime_error("Prefab " + name + " requires a tags map.");
        (*definitions)[name] = std::move(definition);
        wrenSetSlotNull(vm, 0);
    } catch (const std::exception& error) {
        wrenSetSlotString(vm, 0, error.what());
        wrenAbortFiber(vm, 0);
    }
}

}

WrenForeignMethodFn bindWrenPrefabMethod(WrenVM*, const char* module, const char* className, bool isStatic, const char* signature)
{
    if (isStatic && module == std::string_view("world") && className == std::string_view("World")
        && signature == std::string_view("definePrefab_(_,_)"))
        return definePrefab;
    return nullptr;
}

WrenInterpretResult loadWrenPrefabs(WrenVM* vm, const std::string& module, const std::string& source, Json& gameData)
{
    auto definitions = Json::object();
    wrenSetUserData(vm, &definitions);
    auto result = wrenInterpret(vm, module.c_str(), source.c_str());
    if (result == WREN_RESULT_SUCCESS && wrenHasVariable(vm, module.c_str(), "Game")) {
        auto* init = wrenMakeCallHandle(vm, "init(_)");
        wrenEnsureSlots(vm, 2);
        wrenGetVariable(vm, module.c_str(), "Game", 0);
        if (wrenHasModule(vm, "world") && wrenHasVariable(vm, "world", "World"))
            wrenGetVariable(vm, "world", "World", 1);
        else
            wrenSetSlotNull(vm, 1);
        result = wrenCall(vm, init);
        wrenReleaseHandle(vm, init);
    }
    wrenSetUserData(vm, nullptr);
    if (result != WREN_RESULT_SUCCESS || definitions.empty())
        return result;

    auto mobs = gameData.value("mobs", Json::object());
    for (const auto& [name, definition] : definitions.items()) {
        auto& mob = mobs[name];
        if (mob.is_null())
            mob = Json::object();
        mob.update(definition);
        if (!mob.contains("render") || !mob["render"].is_object())
            throw std::runtime_error("Wren prefab " + name + " requires a render map or an existing appearance in game.cfg.");
    }
    gameData["mobs"] = std::move(mobs);
    return result;
}
