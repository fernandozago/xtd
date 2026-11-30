// Entry point of xtd_tests: Catch2 session plus `--lib=<name>[,<name>...]`, which
// restricts the run to the suites (channels, concurrent_cache, logging, pipelines)
// whose test cases are defined under tests/<name>[.cpp|/].
#include "third_party/catch2/catch_amalgamated.hpp"

#include <algorithm>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	constexpr std::string_view libOption = "--lib=";

	// tests/<suite>/<file>.h or tests/<suite>.cpp -> <suite>
	std::string suiteOf(std::string path)
	{
		std::ranges::replace(path, '\\', '/');
		const auto marker = path.rfind("/tests/");
		if (marker == std::string::npos) return {};

		auto suite = path.substr(marker + 7);
		suite = suite.substr(0, suite.find_first_of("/."));
		if (suite == "caches") return "concurrent_cache";
		return suite;
	}

	// Test names are matched by Catch2 as a spec: escape every special character.
	std::string escapeSpec(const std::string& name)
	{
		std::string out;
		for (const char c : name)
		{
			if (!std::isalnum(static_cast<unsigned char>(c)) && c != ' ' && c != '_') out += '\\';
			out += c;
		}
		return out;
	}
}

int main(int argc, char* argv[])
{
	std::vector<std::string> requested;
	std::vector<char*> forwarded;
	for (int i = 0; i < argc; ++i)
	{
		const std::string_view arg = argv[i];
		if (i > 0 && arg.starts_with(libOption))
		{
			std::string list(arg.substr(libOption.size()));
			for (size_t pos = 0; pos <= list.size();)
			{
				const auto end = std::min(list.find(',', pos), list.size());
				if (end > pos) requested.push_back(list.substr(pos, end - pos));
				pos = end + 1;
			}
			if (requested.empty())
			{
				std::cerr << "--lib needs at least one name: --lib=<name>[,<name>...]\n";
				return 2;
			}
		}
		else forwarded.push_back(argv[i]);
	}

	Catch::Session session;
	if (const int rc = session.applyCommandLine(static_cast<int>(forwarded.size()), forwarded.data()); rc != 0)
		return rc;

	if (!requested.empty())
	{
		std::set<std::string> available;
		std::vector<std::pair<std::string, std::string>> cases;
		for (const auto& info : Catch::getRegistryHub().getTestCaseRegistry().getAllInfos())
		{
			auto suite = suiteOf(info->lineInfo.file);
			available.insert(suite);
			cases.emplace_back(std::move(suite), info->name);
		}

		for (const auto& lib : requested)
		{
			if (available.contains(lib)) continue;
			std::cerr << "unknown suite '" << lib << "'. Available:";
			for (const auto& name : available) std::cerr << ' ' << name;
			std::cerr << '\n';
			return 2;
		}

		// Catch2 joins testsOrTags with spaces, so build one comma-separated (OR) spec.
		std::string spec;
		for (const auto& [suite, name] : cases)
		{
			if (std::ranges::find(requested, suite) == requested.end()) continue;
			if (!spec.empty()) spec += ',';
			spec += escapeSpec(name);
		}
		session.configData().testsOrTags.push_back(std::move(spec));
	}

	return session.run();
}
