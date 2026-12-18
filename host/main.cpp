#include "vkApplication.hpp"

#include <iostream>
#include <stdexcept>

static std::filesystem::path search_compiled_shaders()
{
	for (auto curDir = std::filesystem::current_path(); !curDir.empty(); curDir = curDir.parent_path())
	{
		auto candidate = curDir / "shaders";
		if (std::filesystem::is_directory(candidate))
		{
			return candidate;
		}
	}

	throw std::runtime_error("cannot find shaders");
}

int main(int, char**)
{
	try
	{
		auto app = IApplication::make(search_compiled_shaders());
		app->run();
	}
	catch (const std::exception& ex)
	{
		std::cerr << ex.what() << '\n';
	}

	return 0;
}
