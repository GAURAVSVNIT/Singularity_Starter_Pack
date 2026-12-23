// Contract 2 server stub: answers every order and cancel with "not_implemented".
//
//   build/engine --port 9000
//
// Replace `Engine::handle` with your own matching engine. One loop serves every
// connection, so messages are answered one at a time in the order they arrive.

#include <iostream>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "args.hpp"
#include "net.hpp"

using nlohmann::json;

struct Reply {
  std::optional<json> answer;  // to the sender; none for a reset
  json update;                 // to everyone
};

class Engine {
 public:
  Reply handle(const std::string& line) {
    json answer = {{"type", "error"}, {"reason", "malformed"}};
    const json message = line.size() < kMaxLineBytes ? json::parse(line, nullptr, false) : json();
    if (message.is_object()) {
      const json kind = message.value("type", json());
      const json tick = message.value("tick", json(1));
      if (kind == "reset" && tick.is_number_integer() && (tick == 1 || tick == 5 || tick == 10)) {
        seq_ = 0;
        return {std::nullopt, book_update()};
      }
      const json client_id = message.value("client_id", json());
      const json order_id = message.value("order_id", json());
      if (kind == "new_order" && client_id.is_string() && valid_length(client_id.get<std::string>())) {
        answer = {{"type", "ack"}, {"for", "new_order"}, {"client_id", client_id},
                  {"status", "rejected"}, {"reason", "not_implemented"}};
      } else if (kind == "cancel" && order_id.is_number_integer()) {
        answer = {{"type", "ack"}, {"for", "cancel"}, {"order_id", order_id},
                  {"status", "rejected"}, {"reason", "not_implemented"}};
      }
    }
    ++seq_;
    return {answer, book_update()};
  }

 private:
  static constexpr std::size_t kMaxLineBytes = 4096;

  /// 1 to 32 characters, counting UTF-8 characters rather than bytes.
  static bool valid_length(const std::string& text) {
    std::size_t characters = 0;
    for (const char c : text) characters += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    return characters >= 1 && characters <= 32;
  }

  json book_update() const {
    return {{"type", "book_update"}, {"seq", seq_}, {"bids", json::array()}, {"asks", json::array()},
            {"last_trade", nullptr}};
  }

  long long seq_ = 0;
};

struct Client {
  socket_t socket;
  std::string buffer;
};

int main(int argc, char** argv) {
  try {
    net::Runtime runtime;
    const socket_t listener = net::listen_on("127.0.0.1", std::stoi(argument(argc, argv, "port")));
    Engine engine;
    std::vector<Client> clients;
    std::vector<char> chunk(65536);
    for (;;) {
      std::vector<pollfd> ready = {{listener, POLLIN, 0}};
      for (const Client& client : clients) ready.push_back({client.socket, POLLIN, 0});
      if (net::poll_sockets(ready.data(), ready.size(), -1) < 0) throw std::runtime_error("poll failed");

      // Backwards, so dropping a client does not move the ones still to be read.
      for (std::size_t i = clients.size(); i-- > 0;) {
        if (ready[i + 1].revents == 0) continue;
        const long received = net::receive(clients[i].socket, chunk.data(), chunk.size());
        if (received <= 0) {
          net::close_socket(clients[i].socket);
          clients.erase(clients.begin() + static_cast<std::ptrdiff_t>(i));
          continue;
        }
        std::string& buffer = clients[i].buffer;
        buffer.append(chunk.data(), static_cast<std::size_t>(received));
        std::size_t start = 0;
        for (std::size_t end; (end = buffer.find('\n', start)) != std::string::npos; start = end + 1) {
          const Reply reply = engine.handle(buffer.substr(start, end - start));
          // A failed send means the client has gone; the next read drops it.
          if (reply.answer) net::send_all(clients[i].socket, reply.answer->dump() + "\n");
          for (const Client& client : clients) net::send_all(client.socket, reply.update.dump() + "\n");
        }
        buffer.erase(0, start);
      }
      if (ready[0].revents & POLLIN) {
        const socket_t accepted = ::accept(listener, nullptr, nullptr);
        if (accepted != net::kInvalid) {
          net::set_nodelay(accepted);
          clients.push_back({accepted, {}});
        }
      }
    }
  } catch (const std::exception& error) {
    std::cerr << "engine: " << error.what() << std::endl;
    return 2;
  }
}
