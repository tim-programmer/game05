#include <filesystem>
#include <fstream>
#include <spdlog/spdlog.h>
#include "resource.h"
#include "core_util.h"
#include "glob.hpp"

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

        std::vector<uint8_t> load_binary(std::string_view filename, bool use_rp)
        {
            fs::path p{ filename };
            if(!resource_path.empty() && use_rp) {
                p = fs::path(resource_path) / filename;
            }

            std::error_code ec;
            if(!fs::exists(p, ec)) {
                log_throw("File \"{}\" does not exist.", p.string());
            }

            // determine size of the file.
            const size_t f_size = fs::file_size(p, ec);
            if(ec) {
                log_throw("Unable to determine size of file \"{}\"", p.string());
            }

            std::vector<uint8_t> vec;
            std::ifstream f{ p, std::ios::in | std::ios::binary };
            if(!f.is_open() || f.bad()) {
                log_throw("File \"{}\" could not be opened or was bad.", p.string());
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
                log_throw("File \"{}\" does not exist.", p.string());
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
                log_throw("Error parsing json file \"{}\". Error was: {}", filename, e.what());
            }
        }

        toml::value load_toml(std::string_view filename)
        {
            fs::path p;
            if(!resource_path.empty()) {
                p = fs::path(resource_path) / filename;
            } else {
                p = fs::path(filename);
            }

            std::error_code ec;
            if(!fs::exists(p, ec)) {
                log_throw("File \"{}\" does not exist.", p.string());
            }

            try {
                return toml::parse(p, toml::spec::v(1,1,0));
            } catch(std::exception& e) {
                log_throw("Error parsing toml file \"{}\". Error was: {}", filename, e.what());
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
            if (p.parent_path().empty())
                return p.stem().string();
            return (p.parent_path() / p.stem()).string();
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
                    log_throw("No resource path set. Will only write files('{}') relative to the resource path.", filename);
                }
            }

            try {
                // Write out the json file
                std::ofstream ofs(std::string{ p }, std::ios::out | std::ios::trunc);
                if (!ofs.is_open()) {
                    spdlog::critical("Error opening json file \"{}\" for writing.", p.string());
                    return false;
                }
                ofs << json.dump(4);
                ofs.close();
                return static_cast<bool>(ofs);
            } catch (const std::exception& e) {
                spdlog::critical("Error writing json to file \"{}\". Error was: {}", filename, e.what());
                return false;
            }
        }

        /// @brief Writes out a text data to a file.
        ///
        /// @param filename The name of the file to write to. 
        ///  The resource path is not applied to this name.
        /// @param fdata The text data to write.
        ///
        /// @return true if the write was successful, 
        /// @return false if the write failed.
        bool save(std::string_view filename, std::string_view fdata)
        {
            try {
                // Write out the text file
                std::ofstream ofs(std::string{ filename }, std::ios::out | std::ios::trunc);
                if (!ofs.is_open()) {
                    spdlog::critical("Error opening file \"{}\" for writing.", filename);
                    return false;
                }
                ofs << fdata;
                ofs.close();
                return static_cast<bool>(ofs);
            } catch (const std::exception& e) {
                spdlog::critical("Error writing data to file \"{}\". Error was: {}", filename, e.what());
                return false;
            }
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
                log_throw("No resource path set. Will only write files('{}') relative to the resource path.", filename);
            }

            try {
                std::ofstream ofs(std::string{ p }, std::ios::binary | std::ios::out | std::ios::trunc);
                if (!ofs.is_open()) {
                    spdlog::critical("Error opening binary file \"{}\" for writing.", p.string());
                    return false;
                }
                ofs.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
                ofs.close();
                return static_cast<bool>(ofs);
            } catch (const std::exception& e) {
                spdlog::critical("Error writing binary file \"{}\". Error was: {}", filename, e.what());
                return false;
            }
        }

        std::vector<std::pair<std::string, std::string>> GetFilesMatchingPattern(const std::vector<std::string>& patterns)
        {
            std::vector<std::pair<std::string, std::string>> result;
            fs::path rp(get_resource_path());

            for (const auto& pattern : patterns) {
                for (const auto& p : glob::rglob(rp / pattern)) {
                    std::error_code ec;
                    fs::path new_path = fs::relative(p, rp, ec);
                    if (ec || new_path.empty())
                        new_path = p;
                    result.emplace_back(new_path.filename().string(), new_path.string());
                }
            }
            return result;
        }

    } // namespace resource
} // namespace tr
