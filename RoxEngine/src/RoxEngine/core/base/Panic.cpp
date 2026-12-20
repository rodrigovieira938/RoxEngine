#include "RoxEngine/core/base/Panic.hpp"
#include "RoxEngine/core/base/Errors.hpp"
#include "RoxEngine/core/base/Logger.hpp"
#include <iostream>
#include <functional>

namespace RoxEngine {

	int DefaultPanicHandler(IError& error) {
		log::fatal("Application panicked: {}", error.GetError());
		return -1;
	}

	static PanicFunc sPanicHandler = DefaultPanicHandler;
	thread_local static PanicFunc sLocalPanicHandler = nullptr;


	void SetPanicHandler(PanicFunc func)
	{
		sLocalPanicHandler = func;
	}

	void SetGlobalPanicHandler(PanicFunc func)
	{
		if (func == nullptr) {
			
		}
	}

	void Panic(IError& error) {
		if (sLocalPanicHandler == nullptr)
			exit(sPanicHandler(error));
		exit(sLocalPanicHandler(error));
	}
	inline void Panic(const IError& error)
	{
		Panic(error);
	}
}