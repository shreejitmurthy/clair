//
// Created by Shreejit Murthy on 6/2/2026
//

#pragma once

#include <algorithm>
#include <type_traits>
#include <vector>
#include <string>
#include <string_view>
#include <unordered_map>
#include <functional>
#include <iostream>
#include <format>
#include <iomanip>
#include <sstream>
#include <stdexcept>

#define __DEFAULT_SHORT_OPT '!'

#define __PHI 0x9e3779b97f4a7c15ULL

#define __TAB "    "

namespace clair {

class logger {
public:
    // template<typename... Args>
    // static void log(std::string s, Args&&... args) {
    //     auto i = std::format(s, args...);
    //     std::cout << i << std::endl;
    // }
    
    // template<typename... Args>
    // static void runtime_error(const std::string& s, Args&&... args) {
    //     throw std::runtime_error(std::format(s, args...));
    // }
};



enum class ArgumentTypes {
    String = 0,  // default

    // ato/i/f
    Int,
    Double,
    // str/ol/oll/oul/oull
    Long,
    LongLong,
    ULong,
    ULongLong,

    Bool
};
    
class parser {
public:
    parser(const std::string& name) : _name(name) {
        OptionDef n = {"help", __DEFAULT_SHORT_OPT, "Show help and exit.", 0, ArgumentTypes::String};

        // logger::log("Hello, {}", "World!");
    
        options.emplace(n, [this](std::vector<std::string> arg) {
            this->help(arg);
        });
        
    }
    void exec(const std::string& exec) { _exec = exec; }
    void version(const std::string& version) { _version = version; }
    void fatal(bool f) { _fatal = f; }
    void description(const std::string& description) { _description = description; };
    void short_description(const std::string& short_description) { _short_desc = short_description; }
    void enable_short_help(char short_form) { 
        for (auto& o : options) {
            if (o.first.long_name == "help" && o.first.short_name == __DEFAULT_SHORT_OPT) {
                // TODO: set to 'h'
                // o.first.short_name = short_form;
            }
        }
    }
    void notes(const std::string& n) { _notes = n; }
    // the value/s of the option as string vector
    using Callback = std::function<void(std::vector<std::string>)>;
    void option(
        std::string name, 
        Callback cb,
        ArgumentTypes argtype,
        int expect = 1,
        std::string description = "",
        char name_short = __DEFAULT_SHORT_OPT
    ) {
        OptionDef n = {name, name_short, description, expect, argtype};
        for (auto& f : options) {
            /* 
             * The application will behave strange or break if options have the same name, 
             * so these must be runtime errors, fatal enabled or not. 
             */
            if (f.first.long_name == name) {
                throw std::runtime_error(std::format("Already defined {} as long name", name));
            } else if (f.first.short_name == name_short && name_short != __DEFAULT_SHORT_OPT) {
                throw std::runtime_error(std::format("Already defined {} as short name", name_short));
            }
        }

        options[n] = cb;
    }
             
    void option(
        std::string name, 
        Callback cb,
        int expect = 1,
        std::string description = "",
        char name_short = __DEFAULT_SHORT_OPT
    ) {
        option(name, cb, ArgumentTypes::String, expect, description, name_short);
    }

    // Thank you Mr Zozin for this idea:
    // -/name (or --/name) validates and consumes the option without running it.
    // A short alias can be commented out the same way, e.g. -/m.
    void parse(int argc, char** argv) {
        if (argc <= 0 || options.empty()) return;
        if (_exec.empty()) _exec = argv[0];

        const auto find_short = [this](char alias) {
            return std::find_if(options.begin(), options.end(), [alias](const auto& entry) {
                return alias != __DEFAULT_SHORT_OPT && entry.first.short_name == alias;
            });
        };

        for (int i = 1; i < argc;) {
            const std::string_view arg = argv[i++];
            if (!arg.starts_with('-')) continue;

            const bool long_form = arg.starts_with("--");
            auto name = arg.substr(long_form ? 2 : 1);
            const bool commented = name.starts_with('/');
            if (commented) name.remove_prefix(1);

            auto option = options.end();
            if (long_form || commented) {
                option = std::find_if(options.begin(), options.end(), [name](const auto& entry) {
                    return entry.first.long_name == name;
                });
            }
            if (option == options.end() && !long_form && name.size() == 1) {
                option = find_short(name.front());
            }
            if (option == options.end()) {
                auto err = std::format("Unknown option '{}'!\n", arg);
                if (_fatal) throw std::runtime_error(err);
                std::cout << err;
                continue;
            }

            const int first = i;
            while (i < argc && i - first < option->first.expected_args) {
                const std::string_view value = argv[i];
                if (value.size() > 1 && value.front() == '-') {
                    if (value.size() == 2 && find_short(value[1]) != options.end()) break;
                    if (value[1] != '.' && (value[1] < '0' || value[1] > '9')) break;
                }
                ++i;
            }

            if (!commented) {
                option->second(std::vector<std::string>(argv + first, argv + i));
            }
        }
    }
private:
    std::string _name;
    std::string _exec;
    std::string _description;
    std::string _short_desc;
    std::string _version;
    std::string _notes;
    bool _fatal = false;
    bool _help_short_form = false;

    typedef struct OptionDef {
        std::string long_name;
        char short_name;
        std::string desc;
        int expected_args;
        ArgumentTypes expected_type;

        // Options are differentiated by their long and short name.
        bool operator==(OptionDef const& o) const {
            return long_name == o.long_name && short_name == o.short_name;
        }
    } OptionDef;

    typedef struct OptionDefHash {
        std::size_t operator()(OptionDef const& k) const noexcept {
            std::size_t h1 = std::hash<std::string>{}(k.long_name);
            std::size_t h2 = std::hash<char>{}(k.short_name);
            // Fibonacci hashing
            return h1 ^ (h2 + __PHI + (h1 << 6) + (h1 >> 2));
        }
    } OptionDefHash;

    std::unordered_map<OptionDef, Callback, OptionDefHash> options;

    void help(std::vector<std::string>) {
        std::string out = std::format("{} v{} {}\n\n", 
            _name, _version, 
            (_short_desc == "") ? _short_desc : std::format("- {}", _short_desc)
        );

        out += "USAGE\n";
        // out.append(std::format("    {} [GLOBAL_OPTIONS] <command> [COMMAND_OPTIONS] [ARGS...]\n", _exec));
        out.append(std::format(__TAB "{} [OPTIONS] [ARGS...]\n", _exec));
        // out.append(std::format("    {} [OPTIONS] <subcommand> ...\n", _exec));
        out.append(std::format(__TAB "{} --help\n", _exec));
        // out.append(std::format("    {} <command> --help\n", _exec));
        out.append(std::format(__TAB "{} --version\n\n", _exec));

        out += "DESCRIPTION\n";
        out.append(std::format(__TAB "{}\n\n", _description));

        // TODO: Commands support
        // out += "COMMANDS\n";

        auto make_names = [&](const auto& f) {
            bool has_short = f.first.short_name != __DEFAULT_SHORT_OPT;
            return has_short
              ? (std::string("-") + std::string(1, f.first.short_name) + ", --" + f.first.long_name)
              : (std::string("--") + f.first.long_name);   
        };
        std::size_t maxlen = 0;
        for (auto& f : options) maxlen = std::max(maxlen, make_names(f).size());
        std::ostringstream oss;
        // Give option to sort this list in future.
        oss << "OPTIONS\n";
        for (auto& f : options) {
            std::string names = make_names(f);
            oss << "    "
                << std::left << std::setw(static_cast<int>(maxlen + 2)) << names
                << f.first.desc << '\n';
        }
        out += oss.str() + "\n";

        if (_notes != "") out += "NOTES\n" __TAB + _notes;

        std::cout << out << std::endl;
    }
};

/* TODO:
 * - Read args as int and float instead of having to manually convert from string
 * - Features:
 *  - Help info for each option/anything with a description.
 *  - Common options
 *  - Arguments 
 *  - Examples 
 *  - Exit status
 *  - Configuration
 *  - See also
 */

};
