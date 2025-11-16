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
#include <boost/date_time/posix_time/posix_time.hpp>

/**
 * Logging macros for different levels
 *
 * example usage:
 * LOG_INFO << "This is an info message";
 */
#define LOG_TRACE BOOST_LOG_SEV(logging::_global_logger, logging::level::trace)
#define LOG_DEBUG BOOST_LOG_SEV(logging::_global_logger, logging::level::debug)
#define LOG_INFO BOOST_LOG_SEV(logging::_global_logger, logging::level::info)
#define LOG_WARN BOOST_LOG_SEV(logging::_global_logger, logging::level::warning)
#define LOG_ERROR BOOST_LOG_SEV(logging::_global_logger, logging::level::error)
#define LOG_FATAL BOOST_LOG_SEV(logging::_global_logger, logging::level::fatal)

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

namespace logging
{
    namespace sinks = boost::log::sinks;
    namespace src = boost::log::sources;
    namespace expr = boost::log::expressions;
    namespace attrs = boost::log::attributes;
    namespace keywords = boost::log::keywords;

    /**
     * Levels for logging
     *
     * this enum must be in sync with severity_format and severity_ansi_format arrays
     */
    enum level {
        trace,
        debug,
        info,
        warning,
        error,
        fatal
    };

    /**
     * Format strings for Levels in file output
     *
     * this array must be in sync with level enum and severity_ansi_format array
     */
    static const std::array<std::string, 6> severity_format = {
        "[TRACE]",
        "[DEBUG]",
        "[INFO] ",
        "[WARN] ",
        "[ERROR]",
        "[FATAL]"
    };
    
    /**
     * ANSI color format strings for Levels
     *
     * this array must be in sync with level enum and severity_format array
     */
    static const std::array<std::string, 6> severity_ansi_format = {
        "\033[36m" + severity_format[0] + "\033[0m",
        "\033[34m" + severity_format[1] + "\033[0m",
        "\033[32m" + severity_format[2] + "\033[0m",
        "\033[33m" + severity_format[3] + "\033[0m",
        "\033[31m" + severity_format[4] + "\033[0m",
        "\033[1;31;40m" + severity_format[5] + "\033[0m"
    };
    
    constexpr size_t num_levels = static_cast<size_t>(level::fatal) + 1;
    static_assert(severity_format.size() == num_levels, "severity_format array size must match num_levels");
    static_assert(severity_ansi_format.size() == num_levels, "severity_ansi_format array size must match num_levels");

    // Define a global logger with Level
    BOOST_LOG_INLINE_GLOBAL_LOGGER_INIT(global_logger, src::severity_logger_mt<level>)
    {
        src::severity_logger_mt<level> logger(level::info);
        return logger;
    }

    static auto &_global_logger = global_logger::get();

    // Global variables for formatter
    static boost::posix_time::time_facet formatter_facet;
    static std::locale formatter_locale;
    static const uint32_t main_thread_id = static_cast<uint32_t>(std::this_thread::get_id()._Get_underlying_id());

    /**
     * @brief Formatter function in common for console and file sinks
     */
    static void basic_formatter(boost::log::record_view const &rec, boost::log::formatting_ostream &strm, bool colored)
    {
        auto timestamp = rec["TimeStamp"].extract<boost::posix_time::ptime>();
        if (timestamp) {
            std::stringstream timestamp_formatter_stream;
            timestamp_formatter_stream.imbue(formatter_locale);
            timestamp_formatter_stream << timestamp.get();
            strm << timestamp_formatter_stream.str();
        }
        
        auto thread_id = rec["ThreadID"].extract<boost::log::attributes::current_thread_id::value_type>();
        if (thread_id) {
            uint32_t thread_id_value = static_cast<uint32_t>(thread_id.get().native_id());
            if (colored && thread_id_value == main_thread_id) {
                strm << "\33[0;36m"; // Highlight main thread ID
            }
            strm << " " << std::setfill('0') << std::setw(6) << thread_id_value << std::setfill(' ');
        }
        
        int severity = (int) rec["Severity"].extract<level>().get();
        auto message = rec[expr::smessage];
        
        const auto &format_array = colored ? severity_ansi_format : severity_format;
        strm << " " << format_array[severity] << " " << message.get() << std::endl;
    }

    /**
     * @brief Formatter for file sink
     */
    static void file_formatter(boost::log::record_view const &rec, boost::log::formatting_ostream &strm)
    {
        basic_formatter(rec, strm, false);
    }

    /**
     * @brief Formatter for console sink
     */
    static void console_formatter(boost::log::record_view const &rec, boost::log::formatting_ostream &strm)
    {
        basic_formatter(rec, strm, true);
    }

    /**
     * @brief Initialize logging system, this function should be called once at the start of the program
     *
     * For more information about Boost.Log configuration, see: https://www.boost.org/doc/libs/latest/libs/log/doc/html/log/design.html
     *
     * @param log_path Path to the log file
     * @param log_dir Directory where rotated log files will be stored
     * @param show_thread_ids Whether to include thread IDs in log messages
     * @param auto_flush Whether to enable auto flush after each log message (may impact performance)
     */
    static void init_logging(std::string log_path = "log.log", std::string log_dir = "logs", bool show_thread_ids = false, bool auto_flush = true) {
        bool console_supports_ansi = enable_virtual_terminal_processing();

        typedef sinks::synchronous_sink<sinks::text_ostream_backend> ostream_sink_backend;
        typedef sinks::synchronous_sink<sinks::text_file_backend> file_sink_backend;

        boost::shared_ptr<ostream_sink_backend> console_sink = boost::make_shared<ostream_sink_backend>();
        boost::shared_ptr<file_sink_backend> file_sink = boost::make_shared<file_sink_backend>(
            keywords::file_name = log_path,
            keywords::target_file_name = "%Y-%m-%d_%H-%M-%S.log",
            keywords::rotation_size = 50 * 1024 * 1024, // 50 MB
            keywords::open_mode = std::ios_base::out | std::ios_base::app,
            keywords::auto_flush = auto_flush,
            keywords::enable_final_rotation = false
        );

        // Set formatters
        formatter_facet.format("%Y-%m-%d %H:%M:%S.%f");
        formatter_locale = std::locale(std::locale::classic(), &formatter_facet);
        console_sink->set_formatter(console_supports_ansi ? &console_formatter : &file_formatter);
        file_sink->set_formatter(&file_formatter);

        // Set backends parameters
        file_sink->locked_backend()->set_file_collector(sinks::file::make_collector(
            keywords::target = log_dir,
            keywords::min_free_space = 1024 * 1024 * 1024, // 1 GB
            keywords::max_files = 512 // rotation_size * max_files = total max size ~25GB
        ));
        file_sink->locked_backend()->scan_for_files();
        console_sink->locked_backend()->add_stream(boost::shared_ptr<std::ostream>(&std::clog, boost::null_deleter()));

        // Register the sinks
        boost::log::core::get()->add_sink(console_sink);
        boost::log::core::get()->add_sink(file_sink);

        // Add global attributes
        boost::log::core::get()->add_global_attribute("TimeStamp", attrs::local_clock());
        if (show_thread_ids) {
            boost::log::core::get()->add_global_attribute("ThreadID", attrs::current_thread_id());
        }
    }

    static void flush() {
        boost::log::core::get()->flush();
    }
}