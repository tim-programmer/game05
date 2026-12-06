#pragma once

#include <string>

#include <nlohmann/json.hpp>
#include <wren.hpp>

WrenForeignMethodFn bindWrenPrefabMethod(WrenVM*, const char* module, const char* className, bool isStatic, const char* signature);
WrenInterpretResult loadWrenPrefabs(WrenVM*, const std::string& module, const std::string& source, nlohmann::json& gameData);
