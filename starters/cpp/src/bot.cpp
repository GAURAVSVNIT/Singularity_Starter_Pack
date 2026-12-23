// Contract 2 client stub: prints each message type and ends every step.
//
//   build/bot --host 127.0.0.1 --port 9100
//
// Send your orders before `end_step`, at most 5 messages per step.

#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "args.hpp"
#include "net.hpp"

using nlohmann::json;

int main(int argc, char** argv) {
  try {
    net::Runtime runtime;
    const socket_t socket = net::connect_to(argument(argc, argv, "host"), std::stoi(argument(argc, argv, "port")));
    std::string buffer;
    std::vector<char> chunk(65536);
    for (bool open = true; open;) {
      const long received = net::receive(socket, chunk.data(), chunk.size());
      if (received <= 0) break;
      buffer.append(chunk.data(), static_cast<std::size_t>(received));
      std::size_t start = 0;
      for (std::size_t end; open && (end = buffer.find('\n', start)) != std::string::npos; start = end + 1) {
        const json message = json::parse(buffer.substr(start, end - start));
        const std::string type = message.at("type");
        std::cout << type << std::endl;
        if (type == "step") {
          net::send_all(socket, json{{"type", "end_step"}, {"n", message.at("n")}}.dump() + "\n");
        } else if (type == "session_end") {
          open = false;
        }
      }
      buffer.erase(0, start);
    }
    net::close_socket(socket);
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "bot: " << error.what() << std::endl;
    return 2;
  }
}
