#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include "smartelevator/request_csv.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
namespace fs = std::filesystem;
namespace {
const std::string header = "request_id,time_s,src,dst\n";
using Rows = std::vector<Request>;
void check(bool condition, const char* label) {
    if (!condition) throw std::runtime_error(label);
}
bool equal(const Rows& a, const Rows& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Request& x, const Request& y) {
        return x.request_id == y.request_id && x.time_ms == y.time_ms && x.src == y.src && x.dst == y.dst;
    });
}
void failed(const Result<Rows>& result, ErrorCode expected, const char* label) {
    const auto* e = std::get_if<Error>(&result);
    check(e && e->code == expected, label);
}

void serialization(const SimulationConfig& config) {
    const auto generated = std::get<Rows>(generateRequests(config, {250, 10}));
    for (const auto& originals : {generated, Rows{{"Retry1", 0, 0, 1}, {" \t=12 ", 1, 2, 3},
                                                  {u8",\"\r\n\u05e9\u05dc\u05d5\u05dd", 2, -1, 0},
                                                  {std::string("x\0y", 3), 3, 0, -1}}}) {
        const auto csv = std::get<std::string>(requestsCsv(originals));
        const auto parsed = std::get<Rows>(parseRequestCsv(csv, config, originals.size()));
        check(equal(originals, parsed), "generator/exporter to importer round trip changed fields or order");
    }
    auto accepted = parseRequestCsv("\xef\xbb\xbfrequest_id,time_s,src,dst\r\n"
                                    "\"01\",\"3.1000\",-1,+2\r\nRetry1,3100000e-6,0,4", config, 2);
    check(equal(std::get<Rows>(accepted), {{"01", 3100, -1, 2}, {"Retry1", 3100, 0, 4}}),
          "BOM, CRLF, quoting, exact decimal, lexical tie ordering or absence of final newline");
    check(std::get<Rows>(parseRequestCsv(header, config, 0)).empty(), "header-only zero original cohort");
    check(std::get<Rows>(parseRequestCsv("request_id,time_s,src,dst", config, 0)).empty(), "header-only without newline");
}

void numericDomain(const SimulationConfig& c) {
    auto time = [&](std::string lexeme) { return parseRequestCsv(header + "A," + lexeme + ",0,2", c, 1); };
    for (const auto& v : {"0.001", ".001", "00.001000000", "1e-3", "1.e-3", "01.000e-3", "0.0001e+1"})
        check(std::get<Rows>(time(v))[0].time_ms == 1, "equivalent millisecond values");
    check(std::get<Rows>(time("-0E-99999999999999999"))[0].time_ms == 0, "mathematical zero");
    check(std::get<Rows>(time("1000000000"))[0].time_ms == 1000000000000ULL, "exact run clock upper bound");
    for (const auto& v : {"1000000000.001", "4503599627370.496", "18446744073709551.616", "1e99999999999999", "1e-99999999999",
                          "0.00001", "123.123123"}) {
        failed(time(v), ErrorCode::unsupported_domain, "unrepresentable time was not rejected explicitly");
    }
    for (const auto& v : {"", ".", ".e0", "-0.1", "nan", "inf", "1e", "1e+", "1e2x", "0x10", " 1", "1..0", "1.2."})
        failed(time(v), ErrorCode::invalid_input, "malformed time");
    for (const auto& floor : {"", "+", " 0", "3e-1", "1.2", "+-1"})
        failed(parseRequestCsv(header + "F,0," + floor + ",2", c, 1), ErrorCode::invalid_input, "invalid floor");
    failed(parseRequestCsv(header + "F,0,9223372036854775808,2", c, 1), ErrorCode::unsupported_domain, "floor overflow");
    failed(parseRequestCsv(header + "F,0,-9223372036854775809,2", c, 1), ErrorCode::unsupported_domain, "floor underflow");
}

void structure(const SimulationConfig& c) {
    for (const auto& sample : {"", "\"request_id\",time_s,src,dst", "id,time_s,src,dst", "request_id,time_s,src,dst,extra"})
        failed(parseRequestCsv(sample, c, 10), ErrorCode::invalid_input, "invalid literal header");
    for (const auto& body : {"\n", "A,1,0", "A,1,0,1,extra", "A,1,0,1\n\n", "\"A,1,0,1", "A\"B,1,0,1",
                             "\"A\" B,1,0,1", "A,1,0,1\rB,2,0,1", "A,1,0,1\nB,2,0,\xff",
                             ",0,-1,2", "\xc0\x80,0,-1,2", "A,1,3,3", "A,1,-99,1",
                             "A,2,-1,2\nB,1,0,4", "B,0,0,1\nA,0,0,2", u8"\u05d0,0,0,2\nZ,0,0,1"}) {
        failed(parseRequestCsv(header + body, c, 10), ErrorCode::invalid_input, "malformed CSV, cohort or order");
    }
    failed(parseRequestCsv(header + "A,0,0,1\nB,1,0,2\nA,2,0,3", c, 10),
           ErrorCode::conflict, "duplicate non-adjacent ID");
    auto duplicate = parseRequestCsv(header + "A,0,0,1\nA,0,0,2", c, 10);
    check(std::holds_alternative<Error>(duplicate), "duplicate ID at same timestamp");
    auto row = parseRequestCsv(header + "\"with,\nnewline\",0,0,1\nB,1,2,2", c, 10);
    check(std::get<Error>(row).message.find("record 2") != std::string::npos, "logical record number in diagnostic");
    failed(parseRequestCsv(header + "A,0,0,1\nB,1,0,2", c, 1), ErrorCode::resource_limit, "caller request cap");
    const auto id = std::string(128, 'x') + u8"\u05d0";
    failed(parseRequestCsv(header + id + ",0,0,1", c, 1, 129), ErrorCode::resource_limit, "UTF-8 byte cap");
    check(std::get<Rows>(parseRequestCsv(header + id + ",0,0,1", c, 1))[0].request_id == id, "local IDs use no remote byte limit");
    failed(parseRequestCsv(std::string(maxRequestCsvBytes + 1, 'x'), c, 1), ErrorCode::resource_limit, "input byte cap");

    auto config = c;
    for (auto& car : config.building.elevators) { car.floors = {false, 0, 0, {4, 0, -1}}; car.initial_floor = 0; }
    check(std::get<Rows>(parseRequestCsv(header + "Z,0,-1,4", config, 1)).size() == 1, "normalize explicit floors");
    failed(parseRequestCsv(header + "A,0,0,1", config, 1), ErrorCode::infeasible, "unserviceable floor pair");
}

void filesystem(const fs::path& build_dir, const SimulationConfig& config) {
    auto name = fs::u8path(u8"request csv \u05e9\u05dc\u05d5\u05dd " + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    auto directory = build_dir / name;
    check(fs::create_directory(directory), "create exclusive temporary test directory");
    struct Cleanup {
        fs::path dir;
        ~Cleanup() { std::error_code ec; fs::remove(dir / "requests.csv", ec); fs::remove(dir, ec); }
    } cleanup{directory};
    auto path = directory / "requests.csv";
    failed(loadRequestCsv(path, config, 2), ErrorCode::io, "missing CSV");
    { std::ofstream file(path, std::ios::binary); file << header << "ID,0,0,2"; check(bool(file), "write temporary input"); }
    check(equal(std::get<Rows>(loadRequestCsv(path, config, 1)), {{"ID", 0, 0, 2}}), "Unicode filename read");
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 3, "configuration and test directory required");
        auto config = std::get<SimulationConfig>(loadConfig(argv[1]));
        serialization(config);
        numericDomain(config);
        structure(config);
        filesystem(fs::path(argv[2]), config);
        std::cout << "Request CSV import checks passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
