#include "Log.h"

#include "spdlog/spdlog.h"
#include"spdlog/sinks/stdout_color_sinks.h"

namespace FLlib
{
	static std::shared_ptr<spdlog::logger> s_Logger;

	void Log::init()
	{
		if (s_Logger)
			return; 

		spdlog::set_pattern("%^[%T] %n: %v%$");
		s_Logger = spdlog::stdout_color_mt("FLlib");
		s_Logger->set_level(spdlog::level::trace);
	}

	void Log::Print(LogLevel level, const std::string& message)
	{
		if (!s_Logger)
			init();

		switch (level)
		{
		case LogLevel::Trace: s_Logger->trace(message);    break;
		case LogLevel::Info:  s_Logger->info(message);     break;
		case LogLevel::Warn:  s_Logger->warn(message);     break;
		case LogLevel::Error: s_Logger->error(message);    break;
		case LogLevel::Fatal: s_Logger->critical(message); break;
		}
	}
}
