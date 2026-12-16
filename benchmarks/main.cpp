#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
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
        std::cout << "Usage: benchmarks [--lib=<name>[,<name>...]] [--list] [--help]\n"
                     "Release builds save each result to benchmarks/results/<gcc|clang|msvc>/<name>.md\n";
    }

    // Forwards everything written to std::cout and keeps a copy of it.
    class cout_recorder : public std::streambuf
    {
    public:
        cout_recorder() : console_(std::cout.rdbuf(this)) {}
        ~cout_recorder() override { std::cout.rdbuf(console_); }

        cout_recorder(const cout_recorder&) = delete;
        cout_recorder& operator=(const cout_recorder&) = delete;

        std::string text() const { return copy_.str(); }

    protected:
        int_type overflow(int_type ch) override
        {
            if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
            copy_.sputc(traits_type::to_char_type(ch));
            return console_->sputc(traits_type::to_char_type(ch));
        }

        std::streamsize xsputn(const char* data, std::streamsize size) override
        {
            copy_.sputn(data, size);
            return console_->sputn(data, size);
        }

        int sync() override { return console_->pubsync(); }

    private:
        std::streambuf* console_;
        std::stringbuf copy_;
    };

    bool save_result(std::string_view name, const std::string& text)
    {
#if defined(__clang__)
        constexpr auto compiler = "clang";
#elif defined(_MSC_VER)
        constexpr auto compiler = "msvc";
#else
        constexpr auto compiler = "gcc";
#endif
        // Both builds compile with absolute paths, so this is the benchmarks/ source folder.
        const auto directory = std::filesystem::path(__FILE__).parent_path() / "results" / compiler;
        const auto path = directory / (std::string(name) + ".md");

        std::error_code ignored;
        std::filesystem::create_directories(directory, ignored);

        std::ofstream file(path, std::ios::trunc);
        file << text;
        file.close();
        if (!file)
        {
            std::cerr << "Could not save " << path.string() << '\n';
            return false;
        }
        std::cout << "\nSaved to " << path.string() << "\n\n";
        return true;
    }

    int run_and_save(const benchmark_suite& suite)
    {
        std::string text;
        {
            const cout_recorder recorder;
            if (const int result = suite.run(); result != 0) return result;
            std::cout.flush();
            text = recorder.text();
        }
#ifdef NDEBUG
        return save_result(suite.name, text) ? 0 : 1;
#else
        std::cout << "\nNot saved: this is a Debug build, use Release for real results.\n\n";
        return 0;
#endif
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
        else if (const int result = run_and_save(*suite); result != 0)
            return result;
    }
    return 0;
}
