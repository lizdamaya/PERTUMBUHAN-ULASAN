#define _WIN32_WINNT 0x0A00
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "httplib.h"
using namespace std;

double iterPow(double x, long long n) {          // iteratif (naif): Theta(n)
    double result = 1.0;
    for (long long i = 0; i < n; i++) result = result * x;
    return result;
}
double fastPow(double x, long long n) {          // rekursif (cepat): Theta(log n)
    if (n == 0) return 1.0;
    double half = fastPow(x, n / 2);
    if (n % 2 == 0) return half * half;
    return half * half * x;
}
// Median waktu (mikrodetik): 2000 ulangan untuk n <= 1000, 300 ulangan untuk n lebih besar.
double ukur(double (*fn)(double, long long), double x, long long n) {
    int ulang = (n <= 1000) ? 2000 : 300;
    vector<double> t(ulang);
    volatile double sink = fn(x, n);
    for (int i = 0; i < ulang; i++) {
        auto a = chrono::steady_clock::now();
        sink = fn(x, n);
        auto b = chrono::steady_clock::now();
        t[i] = chrono::duration<double, micro>(b - a).count();
    }
    (void)sink;
    nth_element(t.begin(), t.begin() + ulang / 2, t.end());
    return t[ulang / 2];
}
bool hasilSama(double a, double b) {
    if (isinf(a) && isinf(b)) return true;
    return fabs(a - b) <= 1e-9 * max(fabs(a), fabs(b));
}
string num(double v) {                            // JSON: overflow/NaN -> null
    if (isinf(v) || isnan(v)) return "null";
    ostringstream o; o << setprecision(10) << v; return o.str();
}
vector<long long> parseDaftar(const string& s) {
    vector<long long> v; string tok; stringstream ss(s);
    while (getline(ss, tok, ',')) { try { v.push_back(stoll(tok)); } catch (...) {} }
    sort(v.begin(), v.end()); v.erase(unique(v.begin(), v.end()), v.end());
    return v;
}
void galat(httplib::Response& res, const string& pesan) {
    res.status = 400;
    res.set_content("{\"error\":\"" + pesan + "\"}", "application/json");
}

int main() {
    httplib::Server svr;
    svr.set_mount_point("/", "./www");

    // GET /api/proyeksi?r0=1000&g=5&n=24
    svr.Get("/api/proyeksi", [](const httplib::Request& req, httplib::Response& res) {
        try {
            double r0 = stod(req.get_param_value("r0")), g = stod(req.get_param_value("g"));
            long long n = stoll(req.get_param_value("n"));
            if (r0 <= 0 || g < 0 || n < 0 || n > 1000000) return galat(res, "R0 > 0, g >= 0, 0 <= n <= 1000000");
            double x = 1 + g / 100, a = r0 * iterPow(x, n), b = r0 * fastPow(x, n);
            res.set_content("{\"iter\":" + num(a) + ",\"rek\":" + num(b) + ",\"sama\":" + (hasilSama(a, b) ? "true" : "false") + "}",
                            "application/json");
        } catch (...) { galat(res, "input tidak valid"); }
    });

    // GET /api/benchmark?g=5&sizes=1,10,100&iter=1&rek=1
    svr.Get("/api/benchmark", [](const httplib::Request& req, httplib::Response& res) {
        try {
            double g = stod(req.get_param_value("g"));
            bool pi = req.get_param_value("iter") == "1", pr = req.get_param_value("rek") == "1";
            auto u = parseDaftar(req.get_param_value("sizes"));
            if (g < 0 || u.empty() || u.size() > 30 || u.front() < 0 || u.back() > 1000000 || (!pi && !pr))
                return galat(res, "g >= 0, 1-30 ukuran n (0..1000000), pilih minimal satu algoritma");
            double x = 1 + g / 100;
            string out = "{\"rows\":[";
            for (size_t i = 0; i < u.size(); i++) {
                long long n = u[i];
                double a = pi ? ukur(iterPow, x, n) : NAN, b = pr ? ukur(fastPow, x, n) : NAN;
                bool sama = (pi && pr) ? hasilSama(iterPow(x, n), fastPow(x, n)) : true;
                out += string(i ? "," : "") + "{\"n\":" + to_string(n) + ",\"iter\":" + num(a) + ",\"rek\":" + num(b) +
                       ",\"rasio\":" + ((pi && pr) ? num(a / b) : "null") + ",\"sama\":" + (sama ? "true" : "false") + "}";
            }
            res.set_content(out + "]}", "application/json");
        } catch (...) { galat(res, "input tidak valid"); }
    });

    cout << "Server berjalan. Buka http://localhost:8080 di browser (Ctrl+C untuk berhenti)\n";
    if (!svr.listen("127.0.0.1", 8080)) { cerr << "Gagal membuka port 8080 (mungkin sedang dipakai).\n"; return 1; }
    return 0;
}
