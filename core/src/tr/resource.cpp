#include <filesystem>
#include <fstream>
#include <spdlog/spdlog.h>
#include "resource.h"

namespace tr {
namespace resource {

namespace fs = std::filesystem;

namespace {
    std::string resource_path;
}

void set_resource_path(std::string_view base_path)
{
    resource_path = base_path;
}

const std::string& get_resource_path()
{
    return resource_path;
}

std::vector<uint8_t> load_binary(std::string_view filename)
{
    fs::path p;
    if(!resource_path.empty()) {
        p = fs::path(resource_path) / filename;
    } else {
        p = fs::path(filename);
    }

    std::error_code ec;
    if(!fs::exists(p, ec)) {
        spdlog::critical("File \"{}\" does not exist.", p.string());
        throw std::runtime_error("");
    }

    // determine size of the file.
    const size_t f_size = fs::file_size(p, ec);
    if(ec) {
        spdlog::critical("Unable to determine size of file \"{}\"", p.string());
        throw std::runtime_error("");
    }

    std::vector<uint8_t> vec;
    std::ifstream f{ p, std::ios::in | std::ios::binary };
    if(!f.is_open() || f.bad()) {
        spdlog::critical("File \"{}\" could not be opened or was bad.", p.string());
        throw std::runtime_error("");
    }
    // Clear skipping whitespace
    f.unsetf(std::ios::skipws);
    // Reserve space for the file data
    vec.reserve(f_size);
    // Read the file into the vector
    vec.insert(vec.begin(), std::istream_iterator<uint8_t>(f), std::istream_iterator<uint8_t>());
    return vec;
}

std::string load(std::string_view filename)
{
    fs::path p;
    if(!resource_path.empty()) {
        p = fs::path(resource_path) / filename;
    } else {
        p = fs::path(filename);
    }

    std::error_code ec;
    if(!fs::exists(p, ec)) {
        spdlog::critical("File \"{}\" does not exist.", p.string());
        throw std::runtime_error("");
    }

    std::ifstream f{ p };
    std::stringstream ss; 
    ss << f.rdbuf();
    return ss.str();
}

nlohmann::json load_json(std::string_view filename)
{
    // Wrapping asserts from parsing the json to provide more consistent reporting of errors.
    try {
        return nlohmann::json::parse(load(filename));
    } catch(std::exception& e) {
        spdlog::critical("Error parsing json file \"{}\". Error was: {}", filename, e.what());
        throw std::runtime_error("");
    }
}

std::string get_stem(std::string_view filename)
{
    fs::path p(filename);
    return p.stem().string();
}

std::string get_relative_path(std::string_view filename)
{
    fs::path p(filename);
    return p.relative_path().string();
}

std::string parent_path_and_stem(std::string_view filename)
{
    fs::path p(filename);
    return p.parent_path().string() + "/" + p.stem().string();
}

/// @brief Writes out a json file from a nlohmann::json object.
///
/// @param filename The name of the file to write to.
/// @param json A json object to write.
/// @param override If true, will not perform the resource path check
///
/// @return true if the write was successful, 
/// @return false if the write failed.
bool write_json(std::string_view filename, const nlohmann::json& json, bool override)
{
    fs::path p{ filename };
    if(!override) {
        if(!resource_path.empty()) {
            p = fs::path(resource_path) / filename;
        } else {
            spdlog::critical("No resource path set. Will only write files('{}') relative to the resource path.", filename);
            throw std::runtime_error("");
        }
    }

    try {
        // Write out the json file
        std::ofstream ofs( std::string{ p }, std::ios::out | std::ios::trunc );
        ofs << json.dump(4);
        ofs.close();
    } catch(std::exception& e) {
        spdlog::critical("Error writing json to file \"{}\". Error was: {}", filename, e.what());
        return false;
    }
    return true;
}

/// @brief Writes out a binary file from a vector of uint8_t data.
///
/// @param filename The filename to write to
/// @param data The data to write to the file
///
/// @return true if the write was successful, 
/// @return false if the write failed.
bool write_binary(std::string_view filename, const std::vector<uint8_t>& data)
{
    fs::path p;
    if(!resource_path.empty()) {
        p = fs::path(resource_path) / filename;
    } else {
        spdlog::critical("No resource path set. Will only write files('{}') relative to the resource path.", filename);
        throw std::runtime_error("");
    }

    try {
        std::ofstream ofs( std::string{ p }, std::ios::binary | std::ios::out | std::ios::trunc );
        std::copy(data.begin(), data.end(), std::ostream_iterator<uint8_t>(ofs));
        ofs.close();
    } catch(std::exception& e) {
        spdlog::critical("Error writing binary file \"{}\". Error was: {}", filename, e.what());
        return false;
    }
    return true;
}

}
}
