#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <atomic>
#include <algorithm>
#include <random>
#include <fstream>
#include <cmath>
#include <iomanip>

std::atomic<int> successful_requests(0);
std::atomic<int> failed_requests(0);

std::string build_resp(const std::vector<std::string> &args)
{
    std::string resp = "*" + std::to_string(args.size()) + "\r\n";
    for (const auto &arg : args)
    {
        resp += "$" + std::to_string(arg.size()) + "\r\n" + arg + "\r\n";
    }
    return resp;
}

double get_percentile(const std::vector<double> &v, double p)
{
    if (v.empty())
        return 0.0;
    if (p <= 0.0)
        return v.front();
    if (p >= 100.0)
        return v.back();

    double index = (p / 100.0) * (v.size() - 1);
    size_t lower = static_cast<size_t>(std::floor(index));
    size_t upper = static_cast<size_t>(std::ceil(index));

    if (lower == upper)
        return v[lower];

    double weight = index - lower;
    return v[lower] * (1.0 - weight) + v[upper] * weight;
}

// Pre-populate DB and warm up TCP stack
void warmup_and_populate(int num_keys)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return;

    struct sockaddr_in serv_addr;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(6379);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) == 0)
    {
        char buffer[1024];
        // 1. Populate the database with keys so GETs actually hit the LRU cache
        for (int i = 1; i <= num_keys; i++)
        {
            std::string req = build_resp({"SET", "key_" + std::to_string(i), "warmup_val"});
            send(sock, req.c_str(), req.length(), 0);
            read(sock, buffer, 1024);
        }
        // 2. Do a quick burst of GETs to warm up thread scheduling and TCP buffers
        for (int i = 1; i <= 500; i++)
        {
            std::string req = build_resp({"GET", "key_1"});
            send(sock, req.c_str(), req.length(), 0);
            read(sock, buffer, 1024);
        }
    }
    close(sock);
}

void run_benchmark_worker(int num_requests, int thread_id, const std::string &mode, std::vector<double> &local_latencies)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        failed_requests += num_requests;
        return;
    }

    struct sockaddr_in serv_addr;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(6379);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
    {
        failed_requests += num_requests;
        close(sock);
        return;
    }

    local_latencies.reserve(num_requests);
    std::mt19937 rng(thread_id + std::chrono::system_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> op_dist(1, 100);
    std::uniform_int_distribution<int> key_dist(1, 1000);

    char buffer[1024];
    for (int i = 0; i < num_requests; i++)
    {
        int op_roll = op_dist(rng);
        std::string key = "key_" + std::to_string(key_dist(rng));
        std::vector<std::string> args;

        if (mode == "write")
        {
            args = {"SET", key, "val"};
        }
        else if (mode == "read")
        {
            args = (op_roll <= 10) ? std::vector<std::string>{"SET", key, "val"} : std::vector<std::string>{"GET", key};
        }
        else
        {
            if (op_roll <= 50)
                args = {"SET", key, "val"};
            else if (op_roll <= 90)
                args = {"GET", key};
            else
                args = {"DEL", key};
        }

        std::string req = build_resp(args);

        auto start_time = std::chrono::high_resolution_clock::now();
        if (send(sock, req.c_str(), req.length(), 0) < 0)
        {
            failed_requests++;
            continue;
        }

        int valread = read(sock, buffer, 1024);
        auto end_time = std::chrono::high_resolution_clock::now();

        if (valread > 0)
        {
            successful_requests++;
            local_latencies.push_back(std::chrono::duration<double, std::milli>(end_time - start_time).count());
        }
        else
        {
            failed_requests++;
        }
    }
    close(sock);
}

int main(int argc, char *argv[])
{
    // Reset atomic counters defensively
    successful_requests = 0;
    failed_requests = 0;

    int num_threads = 10;
    int requests_per_thread = 2000;
    std::string mode = "mixed";

    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg.find("--threads=") == 0)
            num_threads = std::stoi(arg.substr(10));
        else if (arg.find("--requests=") == 0)
            requests_per_thread = std::stoi(arg.substr(11));
        else if (arg.find("--mode=") == 0)
            mode = arg.substr(7);
    }

    int total_requests = num_threads * requests_per_thread;

    std::cout << "Starting Production Benchmark (" << mode << " mode)...\n";
    std::cout << "Warming up TCP stack and prepopulating LRU cache...\n";
    warmup_and_populate(1000); // Pre-populate 1000 keys

    std::vector<std::vector<double>> all_latencies(num_threads);
    std::vector<std::thread> threads;

    std::cout << "Running load test: " << num_threads << " threads, " << total_requests << " total requests.\n";
    auto start_time = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < num_threads; i++)
    {
        threads.emplace_back(run_benchmark_worker, requests_per_thread, i, mode, std::ref(all_latencies[i]));
    }

    for (auto &t : threads)
    {
        t.join();
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> duration = end_time - start_time;
    double qps = successful_requests.load() / duration.count();

    std::vector<double> global_latencies;
    global_latencies.reserve(successful_requests.load());
    for (const auto &local : all_latencies)
    {
        global_latencies.insert(global_latencies.end(), local.begin(), local.end());
    }

    std::sort(global_latencies.begin(), global_latencies.end());

    double avg_lat = 0;
    for (double l : global_latencies)
        avg_lat += l;
    if (!global_latencies.empty())
        avg_lat /= global_latencies.size();

    double p50 = get_percentile(global_latencies, 50.0);
    double p95 = get_percentile(global_latencies, 95.0);
    double p99 = get_percentile(global_latencies, 99.0);
    double max_lat = global_latencies.empty() ? 0 : global_latencies.back();

    std::cout << "\n=== Benchmark Results ===\n";
    std::cout << "Throughput:   " << qps << " req/sec\n";

    std::cout << "\n=== Latency Distribution (ms) ===\n";
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "Avg: " << avg_lat << " | p50: " << p50 << " | p95: " << p95 << " | p99: " << p99 << " | Max: " << max_lat << "\n";

    std::ofstream csv_file("benchmark_summary.csv", std::ios::app);
    if (csv_file.is_open())
    {
        csv_file.seekp(0, std::ios::end);
        if (csv_file.tellp() == 0)
        {
            csv_file << "threads,mode,qps,avg_lat,p50,p95,p99,max_lat\n";
        }
        csv_file << num_threads << "," << mode << "," << qps << ","
                 << avg_lat << "," << p50 << "," << p95 << "," << p99 << "," << max_lat << "\n";
        csv_file.close();
    }

    return 0;
}