#define CROW_MAIN
#include "./include/crow.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cctype>
#include <ctime>
#include <map>
#include <iomanip>
#include <cmath>

using namespace std;

// ---------- GLOBAL STATE ----------
bool showSteps = true;
double memory = 0.0;

// ---------- UTILITY FUNCTIONS ----------
string formatNum(double d) {
    stringstream ss;
    ss << defaultfloat << setprecision(4) << d;
    return ss.str();
}

string toLower(string s) {
    for (char &c : s) c = tolower(c);
    return s;
}

string now() {
    time_t t = time(nullptr);
    char buf[26];
    ctime_s(buf, sizeof(buf), &t);
    string s = buf;
    if(!s.empty() && s.back() == '\n') s.pop_back();
    return s;
}

// History logic (Writes to file)
void saveHistory(const string& cmd, const string& res) {
    ofstream f("history.txt", ios::app);
    f << "[" << now() << "] " << cmd << " = " << res << endl;
}

// Fixed parseNumber to work within the Crow context
double parseNumber(const string& s) {
    string str = toLower(s);
    if(str == "mr") return memory;
    map<string,double> words{
        {"zero",0}, {"one",1}, {"two",2}, {"three",3}, {"four",4},
        {"five",5}, {"six",6}, {"seven",7}, {"eight",8}, {"nine",9}, {"ten",10}
    };
    if (words.count(str)) return words[str];
    try { return stod(s); } catch(...) { return 0.0; }
}

// ---------- CALCULATION LOGIC ----------
int precedence(char op) {
    if (op == '+' || op == '-') return 1;
    if (op == '*' || op == '/') return 2;
    
    return 0;
}

double apply(double a, double b, char op) {
    if (op == '+') return a + b;
    if (op == '-') return a - b;
    if (op == '*') return a * b;
    if (op == '/') return (b == 0) ? 0 : a / b;
    
    return 0;
}

string normalizeMath(string input) {
    stringstream ss(input);
    string word, result;
    while (ss >> word) {
        string w = toLower(word);
        if (w == "plus" || w == "add" || w == "and") result += "+ ";
        else if (w == "minus" || w == "subtract") result += "- ";
        else if (w == "times" || w == "multiply") result += "* ";
        else if (w == "divide" || w == "over") result += "/ ";
        else result += word + " ";
    }
    return result;
}
std::string convertUnit(const std::vector<std::string>& args) {
    if (args.size() < 2) return "Error: Use format '10 km to miles'";
    
    double value = parseNumber(args[0]);
    std::string from = args[1];
    std::string to = (args.size() > 2) ? args[2] : "";

    double convertedValue = 0;
    bool found = false;

    if (from == "km" && to == "miles") { convertedValue = value * 0.621371; found = true; }
    else if (from == "miles" && to == "km") { convertedValue = value / 0.621371; found = true; }
    else if (from == "c" && to == "f") { convertedValue = value * 9/5 + 32; found = true; }
    else if (from == "f" && to == "c") { convertedValue = (value - 32) * 5/9; found = true; }

    if (found) {
        return formatNum(value) + " " + from + " = " + formatNum(convertedValue) + " " + to;
    }
    return "Error: Unknown units or format. Try '10 km to miles'";
}
string evaluateMath(string expr) {
    vector<double> values;
    vector<char> ops;
    string steps = "";

    try {
        for (size_t i = 0; i < expr.length(); i++) {
            if (isspace(expr[i])) continue;
            if (isalnum(expr[i]) || expr[i] == '.') {
                string temp;
                while (i < expr.length() && (isalnum(expr[i]) || expr[i] == '.')) {
                    temp += expr[i++];
                }
                i--;
                values.push_back(parseNumber(temp));
            }
            else if (expr[i] == '(') ops.push_back('(');
            else if (expr[i] == ')') {
                while (!ops.empty() && ops.back() != '(') {
                    double b = values.back(); values.pop_back();
                    double a = values.back(); values.pop_back();
                    char op = ops.back(); ops.pop_back();
                    double r = apply(a, b, op);
                    values.push_back(r);
                    if (showSteps) steps += formatNum(a) + " " + op + " " + formatNum(b) + " = " + formatNum(r) + "\n";
                }
                if (!ops.empty()) ops.pop_back();
            }
            else if (precedence(expr[i]) > 0) {
                while (!ops.empty() && precedence(ops.back()) >= precedence(expr[i])) {
                    double b = values.back(); values.pop_back();
                    double a = values.back(); values.pop_back();
                    char op = ops.back(); ops.pop_back();
                    double r = apply(a, b, op);
                    values.push_back(r);
                    if (showSteps) steps += formatNum(a) + " " + op + " " + formatNum(b) + " = " + formatNum(r) + "\n";
                }
                ops.push_back(expr[i]);
            }
        }
        while (!ops.empty()) {
            double b = values.back(); values.pop_back();
            double a = values.back(); values.pop_back();
            char op = ops.back(); ops.pop_back();
            double r = apply(a, b, op);
            values.push_back(r);
            if (showSteps) steps += formatNum(a) + " " + op + " " + formatNum(b) + " = " + formatNum(r) + "\n";
        }
        return steps + "Result: " + formatNum(values.back());
    } catch (...) { return "Error: Logic Error"; }
}

// ---------- CROW WEB ROUTES ----------
int main() {
    crow::SimpleApp app;

    CROW_ROUTE(app, "/")([](){
        return crow::mustache::load("index.html").render();
    });

    CROW_ROUTE(app, "/api/execute").methods("POST"_method)([](const crow::request& req){
        auto x = crow::json::load(req.body);
        if (!x) return crow::response(400);

        string raw = x["command"].s();
        string cmd = toLower(raw);
        string result = "";

        // 1. SYSTEM COMMANDS
        if (cmd == "help") {
            result = "Commands: math, convert <val> <from> <to>, time, history, steps on/off, M+ <val>, MR, MC";
        }
        else if (cmd.find(" to ") != std::string::npos) {
        std::vector<std::string> args;
        std::stringstream ss(cmd);
        std::string temp;
            while(ss >> temp) {
                if(temp != "to" && temp != "convert") args.push_back(temp);
            }
            result = convertUnit(args);
        }
        else if (cmd == "steps on") { showSteps = true; result = "Steps ON"; }
        else if (cmd == "steps off") { showSteps = false; result = "Steps OFF"; }
        else if (cmd == "time") { result = now(); }
        else if (cmd == "mc") { memory = 0; result = "Memory Cleared"; }
        else if (cmd == "mr") { result = "Memory = " + formatNum(memory); }
        else if (cmd.find("m+") != string::npos) {
            try {
                memory += stod(cmd.substr(cmd.find("m+")+2));
                result = "Memory Updated: " + formatNum(memory);
            } catch(...) { result = "Use: m+ 5"; }
        }
        else if (cmd == "history") {
            ifstream f("history.txt");
            string line;
            while(getline(f, line)) result += line + "\n";
            if(result.empty()) result = "No history found.";
        }
        else if (cmd == "clearhistory" || "Clear") {
            std::ofstream("history.txt", std::ios::trunc); // Clears the file
           result = "CLEARED_SIGNAL"; // Send a unique flag to the frontend
       }
        // 2. MATH & CONVERSION
        else {
            result = evaluateMath(normalizeMath(cmd));
        }

        saveHistory(raw, result);
        crow::json::wvalue response;
        response["output"] = result;
        return crow::response(response);
    });

    app.port(8080).multithreaded().run();
}