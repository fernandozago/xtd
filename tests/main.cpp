// Entry point of tests: Catch2 session plus `--lib=<name>[,<name>...]`, which
// restricts the run to the suites (channels, concurrent_cache, logging, pipelines)
// whose test cases are defined under tests/<name>[.cpp|/].
#include <catch_amalgamated.hpp>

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
		return suite;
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
		if (!session.configData().testsOrTags.empty())
		{
			std::cerr << "use either --lib or a Catch2 test filter, not both\n";
			return 2;
		}

		const auto& tests = Catch::getRegistryHub().getTestCaseRegistry().getAllInfos();

		std::set<std::string> available;
		for (const auto* test : tests) available.insert(suiteOf(test->lineInfo.file));

		for (const auto& lib : requested)
		{
			if (available.contains(lib)) continue;
			std::cerr << "unknown suite '" << lib << "'. Available:";
			for (const auto& name : available) std::cerr << ' ' << name;
			std::cerr << '\n';
			return 2;
		}

		// Hide the tests of the other suites. A test filter would work too, but Catch2 prints
		// it, and it would have to list every test name.
		for (auto* test : tests)
		{
			if (std::ranges::find(requested, suiteOf(test->lineInfo.file)) == requested.end())
				test->properties = Catch::TestCaseProperties::IsHidden;
		}
	}

	return session.run();
}
