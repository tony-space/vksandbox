#pragma once

#include <memory>

struct IApplication
{
	virtual ~IApplication() = default;
	virtual void run() = 0;

	static std::unique_ptr<IApplication, void (*)(IApplication*)> make();
};
