// Server HTTP/1.1 request reader (app/server/http.cpp): request line, headers, Content-Length,
// Transfer-Encoding and chunked bodies (ChunkedSocketStreambuf), for both the buffered routes and
// the incremental live routes. The input is the raw bytes a network peer sends on one connection.
//
// read_http_request/handle_client live in http.cpp's anonymous namespace, so the source file is
// included here. The input is written into one end of an AF_UNIX socketpair (from a thread, so an
// input bigger than the socket buffer cannot deadlock), the write side is then shut down like a
// client that finished sending, and upstream's own per-connection entry point, handle_client(),
// serves the other end with a stub handler that drains the request body the way the live routes do.
#include "../../app/server/http.cpp"
#include "config.h"  // kDefaultMaxRequestBodyBytes: the server's default request-body cap

#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <istream>
#include <string>
#include <thread>

namespace {

class DrainingHandler final : public minitts::server::IHttpHandler {
public:
    minitts::server::HttpResponse handle(const minitts::server::HttpRequest & request) override {
        size_t total = request.body.size();
        if (request.body_stream != nullptr) {
            char buffer[4096];
            while (*request.body_stream) {
                request.body_stream->read(buffer, sizeof(buffer));
                total += static_cast<size_t>(request.body_stream->gcount());
            }
        }
        return minitts::server::json_response("{\"bytes\":" + std::to_string(total) + "}");
    }
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    int fds[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
        return 0;
    }
    std::thread writer([client = fds[0], data, size] {
        size_t sent = 0;
        while (sent < size) {
            const ssize_t n = send(client, data + sent, size - sent, MSG_NOSIGNAL);
            if (n < 0 && errno == EINTR) {
                continue;
            }
            if (n <= 0) {
                break;  // the server closed its end (request rejected early)
            }
            sent += static_cast<size_t>(n);
        }
        shutdown(client, SHUT_WR);
    });
    {
        DrainingHandler handler;
        minitts::server::UniqueSocket server(fds[1]);  // closed when handle_client is done
        minitts::server::handle_client(server, handler, minitts::server::kDefaultMaxRequestBodyBytes);
    }
    writer.join();
    close(fds[0]);
    return 0;
}
