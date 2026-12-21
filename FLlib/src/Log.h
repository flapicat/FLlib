#pragma once
#include <format>
#include <string>
#include <utility>

namespace FLlib
{
	enum class LogLevel { Trace, Info, Warn, Error, Fatal };

	class Log
	{
	public:
		static void init();

		template<typename... Args>
		static void Write(LogLevel level, std::format_string<Args...> format, Args&&... args)
		{
			Print(level, std::format(format, std::forward<Args>(args)...));
		}
	private:
		static void Print(LogLevel level, const std::string& message);
	};

}

#define LOG_TRACE(...)     ::FLlib::Log::Write(::FLlib::LogLevel::Trace, __VA_ARGS__)
#define LOG_INFO(...)      ::FLlib::Log::Write(::FLlib::LogLevel::Info, __VA_ARGS__)
#define LOG_WARN(...)      ::FLlib::Log::Write(::FLlib::LogLevel::Warn, __VA_ARGS__)
#define LOG_ERROR(...)     ::FLlib::Log::Write(::FLlib::LogLevel::Error, __VA_ARGS__)
#define LOG_FATAL(...)     ::FLlib::Log::Write(::FLlib::LogLevel::Fatal, __VA_ARGS__)
