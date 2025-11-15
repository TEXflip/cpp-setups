#include <fstream>
#include <iostream>
#include <string>
#include <array>

#include <boost/smart_ptr/shared_ptr.hpp>
#include <boost/smart_ptr/make_shared_object.hpp>
#include <boost/log/core.hpp>
#include <boost/log/trivial.hpp>
#include <boost/log/attributes.hpp>
#include <boost/log/sinks/sync_frontend.hpp>
#include <boost/log/sinks/text_ostream_backend.hpp>
#include <boost/log/sinks/text_file_backend.hpp>
#include <boost/log/sources/logger.hpp>
#include <boost/log/sources/record_ostream.hpp>
#include <boost/log/sources/global_logger_storage.hpp>
#include <boost/log/expressions.hpp>
#include <boost/core/null_deleter.hpp>
#include <boost/phoenix/core.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

namespace logging = boost::log;
namespace sinks = boost::log::sinks;
namespace src = boost::log::sources;
namespace expr = boost::log::expressions;
namespace attrs = boost::log::attributes;
namespace keywords = boost::log::keywords;


/**
 * Severity levels for logging
 * 
 * this enum must be in sync with severity_format and severity_ansi_format arrays
 */
enum severity_level
{
    trace,
    debug,
    info,
    warning,
    error,
    fatal
};

/**
 * Format strings for severity levels in file output
 * 
 * this array must be in sync with severity_level enum and severity_ansi_format array
 */
std::array<std::string, 6> severity_format = {
    "[TRACE]",
    "[DEBUG]",
    "[INFO] ",
    "[WARN] ",
    "[ERROR]",
    "[FATAL]"
};

/**
 * ANSI color format strings for severity levels
 * 
 * this array must be in sync with severity_level enum and severity_format array
 */
std::array<std::string, 6> severity_ansi_format = {
    "\033[36m[TRACE]\033[0m",
    "\033[34m[DEBUG]\033[0m",
    "\033[32m[INFO] \033[0m",
    "\033[33m[WARN] \033[0m",
    "\033[31m[ERROR]\033[0m",
    "\033[1;31;40m[FATAL]\033[0m"
};

// Define a global logger with severity level
BOOST_LOG_INLINE_GLOBAL_LOGGER_INIT(global_logger, src::severity_logger_mt<severity_level>)
{
    src::severity_logger_mt<severity_level> logger(severity_level::info);
    return logger;
}

auto& _global_logger = global_logger::get();

/**
 * Logging macros for different severity levels
 * 
 * example usage:
 * LOG_INFO << "This is an info message";
 */
#define LOG_TRACE BOOST_LOG_SEV(_global_logger, severity_level::trace)
#define LOG_DEBUG BOOST_LOG_SEV(_global_logger, severity_level::debug)
#define LOG_INFO BOOST_LOG_SEV(_global_logger, severity_level::info)
#define LOG_WARN BOOST_LOG_SEV(_global_logger, severity_level::warning)
#define LOG_ERROR BOOST_LOG_SEV(_global_logger, severity_level::error)
#define LOG_FATAL BOOST_LOG_SEV(_global_logger, severity_level::fatal)


#ifdef _WIN32
#include <windows.h>

/**
 * @brief Enable ANSI escape codes in Windows console (for colored output).
 * This should return always true for Windows 10 and later
 * 
 * @return true if successful, false otherwise
 */
bool enable_virtual_terminal_processing()
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE)
        return false;
    DWORD dwMode = 0;
    if (!GetConsoleMode(hOut, &dwMode))
        return false;

    dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, dwMode);
    return true;
}
#else
bool enable_virtual_terminal_processing() { return true; }
#endif


/**
 * @brief Formatter function in common for console and file sinks
 */
void basic_formatter(logging::record_view const& rec, logging::formatting_ostream& strm, std::array<std::string, 6> format_array)
{
    auto timestamp = rec["TimeStamp"].extract<boost::posix_time::ptime>();
    auto severity = rec["Severity"].extract<severity_level>();
    auto message = rec[expr::smessage];

    strm << timestamp.get() << " " << format_array[(int) severity.get()] << " " << message.get() << std::endl;
}

/**
 * @brief Formatter for file sink
 */
void file_formatter(logging::record_view const& rec, logging::formatting_ostream& strm)
{
    basic_formatter(rec, strm, severity_format);
}

/**
 * @brief Formatter for console sink
 */
void console_formatter(logging::record_view const& rec, logging::formatting_ostream& strm)
{
    basic_formatter(rec, strm, severity_ansi_format);
}

/**
 * @brief Initialize logging system, this function should be called once at the start of the program
 * 
 * For more information about Boost.Log configuration, see: https://www.boost.org/doc/libs/latest/libs/log/doc/html/log/design.html
 * 
 * @param log_path Path to the log file
 * @param log_dir Directory where rotated log files will be stored
 */
void init_logging(std::string log_path = "log.log", std::string log_dir = "logs")
{
    bool console_supports_ansi = enable_virtual_terminal_processing();

    typedef sinks::synchronous_sink<sinks::text_ostream_backend> ostream_sink_backend;
    typedef sinks::synchronous_sink<sinks::text_file_backend> file_sink_backend;

    boost::shared_ptr<ostream_sink_backend> console_sink = boost::make_shared<ostream_sink_backend>();
    boost::shared_ptr<file_sink_backend> file_sink = boost::make_shared<file_sink_backend>(
        keywords::file_name = log_path,
        keywords::target_file_name = "%Y-%m-%d_%H-%M-%S.log",
        keywords::rotation_size = 20 * 1024 * 1024, // 20 MB
        keywords::open_mode = std::ios_base::out | std::ios_base::app,
        keywords::enable_final_rotation = false
    );

    // Set formatters
    console_sink->set_formatter(console_supports_ansi ? &console_formatter : &file_formatter);
    file_sink->set_formatter(&file_formatter);
    
    // Set backends parameters
    file_sink->locked_backend()->set_file_collector(sinks::file::make_collector(
        keywords::target = log_dir,
        keywords::max_size = 1024 * 1024 * 1024, // 1 GB
        keywords::min_free_space = 1024 * 1024 * 1024 // 1 GB
    ));
    file_sink->locked_backend()->scan_for_files();
    console_sink->locked_backend()->add_stream(boost::shared_ptr<std::ostream>(&std::clog, boost::null_deleter()));


    // Register the sinks
    logging::core::get()->add_sink(console_sink);
    logging::core::get()->add_sink(file_sink);

    // Add global attributes
    logging::core::get()->add_global_attribute("TimeStamp", attrs::local_clock());
}