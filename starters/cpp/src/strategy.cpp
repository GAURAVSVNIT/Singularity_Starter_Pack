// Contract 1 stub: reads prices.csv and writes a valid weights.csv of zeros.
//
//   build/strategy --data prices.csv --out weights.csv
//
// Replace the zeros with your own strategy.

#include <fstream>
#include <iostream>
#include <string>

#include "args.hpp"

int main(int argc, char** argv) {
  try {
    const std::string data = argument(argc, argv, "data");
    std::ifstream prices(data, std::ios::binary);
    if (!prices) throw std::runtime_error("cannot read " + data);
    std::ofstream weights(argument(argc, argv, "out"), std::ios::binary);  // binary: no CRLF on Windows
    weights << "date,ticker,weight\n";

    std::string line;
    std::getline(prices, line);  // the header, with the byte-order mark Excel adds
    while (std::getline(prices, line)) {
      // Columns: date,ticker,open,high,low,close,volume. When you read to the end
      // of a row, drop the '\r' that Windows files leave there.
      const std::size_t first = line.find(',');
      if (first == std::string::npos) continue;  // blank line
      const std::size_t second = line.find(',', first + 1);
      weights << line.substr(0, second) << ",0\n";
    }
    if (!weights.flush()) throw std::runtime_error("cannot write the weights file");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "strategy: " << error.what() << std::endl;
    return 2;
  }
}
