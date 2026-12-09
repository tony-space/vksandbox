#pragma once

#include <memory>

struct IApplication
{
#ifdef NDEBUG
	static constexpr bool kDebugBuild = false;
#else
	static constexpr bool kDebugBuild = true;
#endif // NDEBUG
	static constexpr int kWidth = 1280;
	static constexpr int kHeight = 800;

	virtual ~IApplication() = default;
	virtual void run() = 0;

	static std::unique_ptr<IApplication, void (*)(IApplication*)> make();
};
