#include "Log.h"

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>

std::shared_ptr<spdlog::logger> Log::s_CoreLogger;
std::shared_ptr<spdlog::logger> Log::s_ClientLogger;
std::shared_ptr<spdlog::logger> Log::s_FileLogger;
std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> Log::s_ConsoleSink;

void Log::Init() {

    time_t t = time(&t);
    auto t_str = std::to_string(t);
    const auto log_dir = "Logs/Log_" + t_str + ".txt";

    spdlog::set_pattern("%^[%T] %n: %v%$");
    s_CoreLogger = spdlog::stdout_color_mt("CORE");
    s_FileLogger = spdlog::basic_logger_mt(
            "CORE_LOGGER",
            log_dir);
    s_CoreLogger->set_level(spdlog::level::trace);
    s_FileLogger->set_level(spdlog::level::trace);
    s_ClientLogger = spdlog::stdout_color_mt("CLIENT");
    s_ClientLogger->set_level(spdlog::level::trace);

    s_ConsoleSink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(512);
    s_ConsoleSink->set_pattern("[%T] [%l] %n: %v");
    s_CoreLogger->sinks().push_back(s_ConsoleSink);
    s_ClientLogger->sinks().push_back(s_ConsoleSink);
}
