#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include <iostream>
#include <string_view>
#include <vector>

int run_channels_benchmark();
int run_concurrent_cache_benchmark();
int run_memory_pools_benchmark();
int run_pipelines_benchmark();

namespace
{
    struct benchmark_suite
    {
        std::string_view name;
        int (*run)();
    };

    // One entry per benchmarks/<name>.cpp; <name> is the --lib=<name> value.
    constexpr benchmark_suite suites[] = {
        { "channels", run_channels_benchmark },
        { "concurrent_cache", run_concurrent_cache_benchmark },
        { "memory_pools", run_memory_pools_benchmark },
        { "pipelines", run_pipelines_benchmark },
    };

    void usage()
    {
        std::cout << "Usage: benchmarks [--lib=<name>[,<name>...]] [--list] [--help]\n";
    }
}

int main(int argc, char* argv[])
{
    std::vector<const benchmark_suite*> selected;
    bool has_selection = false;
    bool list = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg{ argv[i] };
        if (arg == "--help" || arg == "-h")
        {
            usage();
            return 0;
        }
        if (arg == "--list")
        {
            list = true;
            continue;
        }
        if (!arg.starts_with("--lib="))
        {
            std::cerr << "Unknown argument: " << arg << '\n';
            usage();
            return 2;
        }

        has_selection = true;
        auto names = arg.substr(6);
        do
        {
            const auto comma = names.find(',');
            const auto name = names.substr(0, comma);
            const benchmark_suite* found = nullptr;
            for (const auto& suite : suites)
            {
                if (suite.name == name)
                {
                    found = &suite;
                    break;
                }
            }
            if (!found)
            {
                std::cerr << "Unknown benchmark: " << name << "\nAvailable:";
                for (const auto& suite : suites) std::cerr << ' ' << suite.name;
                std::cerr << '\n';
                return 2;
            }
            selected.push_back(found);
            if (comma == std::string_view::npos) break;
            names.remove_prefix(comma + 1);
        } while (true);
    }

    if (!has_selection)
        for (const auto& suite : suites) selected.push_back(&suite);

    for (const auto* suite : selected)
    {
        if (list)
            std::cout << suite->name << '\n';
        else if (const int result = suite->run(); result != 0)
            return result;
    }
    return 0;
}
