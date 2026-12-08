#include "vkApplication.hpp"

#include <stdexcept>
#include <iostream>

int main(int, char**)
{
	try
	{
		auto app = IApplication::make();
		app->run();
	}
	catch (const std::exception& ex)
	{
		std::cerr << ex.what() << '\n';
	}

	return 0;
}
