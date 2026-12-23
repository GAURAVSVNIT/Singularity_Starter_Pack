// Thin portable layer over BSD sockets and Winsock, for the engine and the bot.
#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
#else
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
#endif

namespace net {

#ifdef _WIN32
inline const socket_t kInvalid = INVALID_SOCKET;
#else
inline const socket_t kInvalid = -1;
#endif

/// Starts the socket library for the life of the object (a no-op off Windows).
struct Runtime {
  Runtime() {
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("WSAStartup failed");
#endif
  }
  ~Runtime() {
#ifdef _WIN32
    WSACleanup();
#endif
  }
  Runtime(const Runtime&) = delete;
  Runtime& operator=(const Runtime&) = delete;
};

inline void close_socket(socket_t s) {
#ifdef _WIN32
  closesocket(s);
#else
  ::close(s);
#endif
}

/// Waits until one of `fds` is readable; timeout_ms < 0 waits for ever.
inline int poll_sockets(pollfd* fds, std::size_t count, int timeout_ms) {
#ifdef _WIN32
  return WSAPoll(fds, static_cast<ULONG>(count), timeout_ms);
#else
  return ::poll(fds, static_cast<nfds_t>(count), timeout_ms);
#endif
}

/// Sends every byte; false if the peer has gone.
inline bool send_all(socket_t s, std::string_view data) {
  int flags = 0;
#ifdef MSG_NOSIGNAL
  flags = MSG_NOSIGNAL;  // a closed peer must not kill the process with SIGPIPE
#endif
  while (!data.empty()) {
    auto sent = ::send(s, data.data(), static_cast<int>(data.size()), flags);
    if (sent <= 0) return false;
    data.remove_prefix(static_cast<std::size_t>(sent));
  }
  return true;
}

/// Receives up to `capacity` bytes; 0 or negative means closed or failed.
inline long receive(socket_t s, char* buffer, std::size_t capacity) {
  return static_cast<long>(::recv(s, buffer, static_cast<int>(capacity), 0));
}

inline void set_nodelay(socket_t s) {
  int on = 1;
  ::setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof(on));
}

namespace detail {
inline addrinfo* resolve(const std::string& host, int port, bool passive) {
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  if (passive) hints.ai_flags = AI_PASSIVE;
  addrinfo* result = nullptr;
  if (::getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &result) != 0 || result == nullptr) {
    throw std::runtime_error("cannot resolve " + host);
  }
  return result;
}
}  // namespace detail

/// A listening TCP socket bound to host:port.
inline socket_t listen_on(const std::string& host, int port) {
  addrinfo* address = detail::resolve(host, port, true);
  socket_t s = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
#ifndef _WIN32
  // Lets a restarted exchange rebind at once. Not on Windows, where
  // SO_REUSEADDR would let two exchanges share one port.
  int on = 1;
  ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
#endif
  bool ok = s != kInvalid && ::bind(s, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0 &&
            ::listen(s, SOMAXCONN) == 0;
  ::freeaddrinfo(address);
  if (!ok) {
    if (s != kInvalid) close_socket(s);
    throw std::runtime_error("cannot listen on " + host + ":" + std::to_string(port));
  }
  return s;
}

/// A connected TCP socket with Nagle's algorithm off.
inline socket_t connect_to(const std::string& host, int port) {
  addrinfo* address = detail::resolve(host, port, false);
  socket_t s = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
  bool ok = s != kInvalid && ::connect(s, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0;
  ::freeaddrinfo(address);
  if (!ok) {
    if (s != kInvalid) close_socket(s);
    throw std::runtime_error("cannot connect to " + host + ":" + std::to_string(port));
  }
  set_nodelay(s);
  return s;
}

}  // namespace net
