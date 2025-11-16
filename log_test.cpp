#include <logging_setup.hpp>

int main()
{
    logging::init_logging();

    LOG_TRACE << "trace";
    LOG_DEBUG << "debug";
    LOG_INFO << "info";
    LOG_WARN << "warning";
    LOG_ERROR << "error";
    LOG_FATAL << "fatal";
        
    return 0;
}