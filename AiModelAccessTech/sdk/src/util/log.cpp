#include "../../include/util/log.h"

namespace mylog {
std::shared_ptr<spdlog::logger> g_logger;

void log_init(const std::string &logger_name, const log_settings &config) {
  // 1.判断日志器是否异步
  // 2.判断日志输出目标 stdout/file
  // 3.创建日志器

  if (config.async) {
    if (config.path == "stdout") {
      g_logger =
          spdlog::stdout_color_mt<spdlog::async_factory>(logger_name.c_str());
    } else {
      g_logger = spdlog::basic_logger_mt<spdlog::async_factory>(
          logger_name.c_str(), "MyLog.log");
    }
  } else {
    if (config.path == "stdout") {
      g_logger = spdlog::stdout_color_mt(logger_name.c_str());
    } else {
      g_logger = spdlog::basic_logger_mt(logger_name.c_str(), "MyLog.log");
    }
  }
  // 4.设置日志级别
  g_logger->set_level(static_cast<spdlog::level::level_enum>(config.level));
  // 5.设置日志格式
  g_logger->set_pattern(config.format);
}

} // namespace mylog