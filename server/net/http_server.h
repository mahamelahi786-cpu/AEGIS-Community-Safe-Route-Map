#pragma once
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

#include "server/common/json.h"
#include "server/ds/blocking_queue.h"

struct Request {
    std::string method;
    std::string path;
    std::string query;
    std::string body;
    std::map<std::string, std::string> headers;  // header names in lowercase
};

struct Response {
    int status = 200;
    std::string body;
};

// One unit of work. Held in a shared_ptr so the worker can finish safely
// even if the connection thread has stopped waiting.
struct Job {
    Request req;
    Response resp;
    bool done = false;
    std::mutex m;
    std::condition_variable cv;
};

inline Response makeError(int status, const std::string& code, const std::string& msg) {
    Response r;
    r.status = status;
    r.body = errorJson(code, msg);
    return r;
}

class HttpServer {
public:
    typedef std::function<Response(const Request&)> Handler;

    HttpServer(int port, const std::string& origin, Handler handler)
        : port_(port), origin_(origin), handler_(handler),
          queue_(QUEUE_CAP), stop_(false), active_(0) {}

    void stop() { stop_ = true; }

    // Number of jobs waiting in the circular queue (shown in /admin/stats).
    size_t queueDepth() { return queue_.size(); }

    int run() {
        int lfd = socket(AF_INET, SOCK_STREAM, 0);
        if (lfd < 0) { perror("socket"); return 1; }
        int yes = 1;
        setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

        sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons((uint16_t)port_);
        if (bind(lfd, (sockaddr*)&addr, sizeof addr) < 0) {
            perror("bind");
            close(lfd);
            return 1;
        }
        if (listen(lfd, 128) < 0) {
            perror("listen");
            close(lfd);
            return 1;
        }

        // Single worker thread: the only thread that touches data and files.
        worker_ = std::thread([this] {
            std::shared_ptr<Job> job;
            while (queue_.pop(job)) {
                Response r;
                try {
                    r = handler_(job->req);
                } catch (...) {
                    r = makeError(500, "SERVER_ERROR", "Internal error");
                }
                {
                    std::lock_guard<std::mutex> lk(job->m);
                    job->resp = r;
                    job->done = true;
                }
                job->cv.notify_one();
            }
        });

        // Timer: every 10 seconds a TICK job goes through the same queue.
        timer_ = std::thread([this] {
            while (!stop_) {
                for (int i = 0; i < 100 && !stop_; i++)
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                if (stop_) break;
                std::shared_ptr<Job> tick = std::make_shared<Job>();
                tick->req.method = "TICK";
                tick->req.path = "/";
                queue_.push(tick);
            }
        });

        while (!stop_) {
            pollfd p;
            p.fd = lfd;
            p.events = POLLIN;
            p.revents = 0;
            int pr = poll(&p, 1, 500);
            if (pr <= 0) continue;
            int fd = accept(lfd, nullptr, nullptr);
            if (fd < 0) continue;

            timeval rt;
            rt.tv_sec = 1;
            rt.tv_usec = 0;
            setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rt, sizeof rt);
            timeval st;
            st.tv_sec = 5;
            st.tv_usec = 0;
            setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &st, sizeof st);

            if (active_ >= MAX_CONN) {
                Response r = makeError(503, "BUSY", "Server busy");
                sendAll(fd, buildResponse(r.status, r.body));
                close(fd);
                continue;
            }
            active_++;
            std::thread([this, fd] {
                handleConnection(fd);
                close(fd);
                active_--;
            }).detach();
        }

        timer_.join();
        queue_.close();
        worker_.join();
        for (int i = 0; i < 30 && active_ > 0; i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        close(lfd);
        return 0;
    }

private:
    static constexpr size_t MAX_HEADER = 8192;
    static constexpr size_t MAX_BODY = 4096;
    static constexpr int MAX_CONN = 128;
    static constexpr size_t QUEUE_CAP = 256;

    static const char* statusText(int s) {
        switch (s) {
            case 200: return "OK";
            case 201: return "Created";
            case 204: return "No Content";
            case 400: return "Bad Request";
            case 401: return "Unauthorized";
            case 403: return "Forbidden";
            case 404: return "Not Found";
            case 408: return "Request Timeout";
            case 409: return "Conflict";
            case 413: return "Payload Too Large";
            case 423: return "Locked";
            case 429: return "Too Many Requests";
            case 431: return "Request Header Fields Too Large";
            case 500: return "Internal Server Error";
            case 503: return "Service Unavailable";
            default: return "Unknown";
        }
    }

    std::string buildResponse(int status, const std::string& body) const {
        std::string out = "HTTP/1.1 " + std::to_string(status) + " " + statusText(status) + "\r\n";
        out += "Content-Type: application/json\r\n";
        out += "Content-Length: " + std::to_string(status == 204 ? 0 : body.size()) + "\r\n";
        out += "Cache-Control: no-store\r\n";
        out += "X-Content-Type-Options: nosniff\r\n";
        out += "Access-Control-Allow-Origin: " + origin_ + "\r\n";
        out += "Vary: Origin\r\n";
        out += "Access-Control-Allow-Methods: GET, POST, PUT, OPTIONS\r\n";
        out += "Access-Control-Allow-Headers: Content-Type, Authorization\r\n";
        out += "Connection: close\r\n\r\n";
        if (status != 204) out += body;
        return out;
    }

    static void sendAll(int fd, const std::string& data) {
        size_t sent = 0;
        while (sent < data.size()) {
            ssize_t n = send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
            if (n <= 0) {
                if (n < 0 && errno == EINTR) continue;
                return;
            }
            sent += (size_t)n;
        }
    }

    static std::string trim(const std::string& s) {
        size_t a = 0, b = s.size();
        while (a < b && isspace((unsigned char)s[a])) a++;
        while (b > a && isspace((unsigned char)s[b - 1])) b--;
        return s.substr(a, b - a);
    }

    // Returns 0 on success, an HTTP status (400/408/413/431) to send back,
    // or -1 to close the connection silently.
    static int readRequest(int fd, Request& req) {
        typedef std::chrono::steady_clock Clock;
        Clock::time_point deadline = Clock::now() + std::chrono::seconds(5);

        std::string buf;
        char tmp[2048];
        size_t headEnd = std::string::npos;
        while (headEnd == std::string::npos) {
            if (Clock::now() > deadline) return 408;
            ssize_t n = recv(fd, tmp, sizeof tmp, 0);
            if (n == 0) return -1;
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) continue;
                return -1;
            }
            buf.append(tmp, (size_t)n);
            headEnd = buf.find("\r\n\r\n");
            if (headEnd == std::string::npos && buf.size() > MAX_HEADER) return 431;
        }
        if (headEnd > MAX_HEADER) return 431;

        std::string head = buf.substr(0, headEnd);
        std::istringstream lines(head);
        std::string line;
        if (!std::getline(lines, line)) return 400;
        if (!line.empty() && line.back() == '\r') line.pop_back();

        std::istringstream first(line);
        std::string target, version;
        if (!(first >> req.method >> target >> version)) return 400;
        if (version.compare(0, 7, "HTTP/1.") != 0) return 400;
        if (target.empty() || target[0] != '/') return 400;

        size_t q = target.find('?');
        if (q == std::string::npos) {
            req.path = target;
        } else {
            req.path = target.substr(0, q);
            req.query = target.substr(q + 1);
        }

        while (std::getline(lines, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            size_t c = line.find(':');
            if (c == std::string::npos || c == 0) return 400;
            std::string name = line.substr(0, c);
            for (size_t k = 0; k < name.size(); k++)
                name[k] = (char)tolower((unsigned char)name[k]);
            req.headers[name] = trim(line.substr(c + 1));
        }

        if (req.headers.count("transfer-encoding")) return 400;

        size_t bodyLen = 0;
        std::map<std::string, std::string>::iterator cl = req.headers.find("content-length");
        if (cl != req.headers.end()) {
            const std::string& v = cl->second;
            if (v.empty() || v.size() > 12) return 400;
            for (size_t k = 0; k < v.size(); k++)
                if (v[k] < '0' || v[k] > '9') return 400;
            unsigned long long len = strtoull(v.c_str(), nullptr, 10);
            if (len > MAX_BODY) return 413;
            bodyLen = (size_t)len;
        }

        std::string body = buf.substr(headEnd + 4);
        if (body.size() > bodyLen) body.resize(bodyLen);
        while (body.size() < bodyLen) {
            if (Clock::now() > deadline) return 408;
            ssize_t n = recv(fd, tmp, sizeof tmp, 0);
            if (n == 0) return -1;
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) continue;
                return -1;
            }
            body.append(tmp, (size_t)n);
        }
        if (body.size() > bodyLen) body.resize(bodyLen);
        req.body = body;
        return 0;
    }

    void handleConnection(int fd) {
        Request req;
        int rc = readRequest(fd, req);
        if (rc != 0) {
            if (rc > 0) {
                const char* code = "BAD_REQUEST";
                const char* msg = "Bad request";
                if (rc == 408) { code = "TIMEOUT"; msg = "Request took too long"; }
                if (rc == 413) { code = "TOO_LARGE"; msg = "Request body too large"; }
                if (rc == 431) { code = "HEADERS_TOO_LARGE"; msg = "Request headers too large"; }
                Response r = makeError(rc, code, msg);
                sendAll(fd, buildResponse(r.status, r.body));
            }
            return;
        }

        // CORS preflight is answered here without using the queue.
        if (req.method == "OPTIONS") {
            sendAll(fd, buildResponse(204, ""));
            return;
        }

        std::shared_ptr<Job> job = std::make_shared<Job>();
        job->req = req;
        if (!queue_.push(job)) {
            Response r = makeError(503, "BUSY", "Server busy");
            sendAll(fd, buildResponse(r.status, r.body));
            return;
        }

        std::unique_lock<std::mutex> lk(job->m);
        bool ok = job->cv.wait_for(lk, std::chrono::seconds(10), [&] { return job->done; });
        Response r = ok ? job->resp : makeError(503, "TIMEOUT", "Server took too long");
        lk.unlock();
        sendAll(fd, buildResponse(r.status, r.body));
    }

    int port_;
    std::string origin_;
    Handler handler_;
    BlockingQueue<std::shared_ptr<Job> > queue_;
    std::atomic<bool> stop_;
    std::atomic<int> active_;
    std::thread worker_;
    std::thread timer_;
};
