#define CROW_MAIN
#include "./include/crow.h" // Get this from https://github.com/CrowCpp/Crow
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cctype>
#include <ctime>
#include <map>
#include <iomanip>
#include <cmath>
#include <vector>
using namespace std;



// GLOBAL STATE (Maintains values between web clicks)
double memory = 0.0;
bool showSteps = true; 

// --- RESTORED LOGIC FUNCTIONS ---


string formatNum(double d) {
    stringstream ss;
    ss << defaultfloat << setprecision(4) << d; // Removes trailing zeros
    return ss.str();
}
string toLower(string s) {
    for (char &c : s) c = tolower(c);
    return s;
}

// Fixed parseNumber to handle words and Memory
double parseNumber(const std::string& s) {
    std::string str = toLower(s);
    if (str == "mr") return memory;
    
    // Map of words to numbers
    std::map<std::string, double> words{
        {"zero",0}, {"one",1}, {"two",2}, {"three",3}, {"four",4},
        {"five",5}, {"six",6}, {"seven",7}, {"eight",8}, {"nine",9}, {"ten",10}
    };
    
    if (words.count(str)) return words[str];
    
    try { 
        return std::stod(s); 
    } catch(...) { 
        return 0.0; 
    }
}
string normalizeMath(string input) {
    stringstream ss(input);
    string word, result;
    while (ss >> word) {
        string w = toLower(word);
        if (w == "plus" || w == "add") result += "+ ";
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


std::string evaluateMath(std::string expr) {
    std::vector<double> values;
    std::vector<char> ops;
    std::string steps = "";

    for (size_t i = 0; i < expr.length(); i++) {
        if (isspace(expr[i])) continue;

        // --- NEW WORD & NUMBER HANDLING ---
        if (isalnum(expr[i]) || expr[i] == '.') {
            std::string temp;
            while (i < expr.length() && (isalnum(expr[i]) || expr[i] == '.')) {
                temp += expr[i++];
            }
            i--;
            
            // This is the secret: we use parseNumber on EVERY word/number found
            values.push_back(parseNumber(temp)); 
        }
        // --- END WORD HANDLING ---

        else if (expr[i] == '(') {
            ops.push_back('(');
        }
        else if (expr[i] == ')') {
            while (!ops.empty() && ops.back() != '(') {
                if (values.size() < 2) break;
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
                if (values.size() < 2) break;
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
    
    while (!ops.empty() && values.size() >= 2) {
        double b = values.back(); values.pop_back();
        double a = values.back(); values.pop_back();
        char op = ops.back(); ops.pop_back();
        double r = apply(a, b, op);
        values.push_back(r);
        if (showSteps) steps += formatNum(a) + " " + op + " " + formatNum(b) + " = " + formatNum(r) + "\n";
    }

    if (values.empty()) return "Error: Invalid Expression";
    return steps + "Result: " + formatNum(values.back());
}
string now() {
    time_t t = time(nullptr);
    char buf[26];
    ctime_s(buf, sizeof(buf), &t); // Safer version for Windows
    string s = buf;
    if(!s.empty()) s.pop_back(); // Remove newline
    return s;
}

// ---------- CROW BACKEND INTEGRATION ----------
// ... keep your helper functions (formatNum, normalizeMath, apply, etc.) ...

int main() {
    crow::SimpleApp app;

    CROW_ROUTE(app, "/")([](){
        return crow::mustache::load("index.html").render();
    });

    CROW_ROUTE(app, "/api/execute").methods("POST"_method)([](const crow::request& req){
        auto x = crow::json::load(req.body);
        if (!x) return crow::response(400);

        string cmd = toLower(x["command"].s());
        string result = "";

        // 1. SETTINGS & SYSTEM COMMANDS
        if (cmd == "step on") {
            showSteps = true;
            result = "Step-by-step mode: ENABLED";
        } 
        else if (cmd == "step off") {
            showSteps = false;
            result = "Step-by-step mode: DISABLED";
        }
        else if (cmd == "time") {
            result = "System Time: " + now();
        }
        // 2. UNIT CONVERSION LOGIC
    // If the command contains "to", we treat it as a conversion
        else if (cmd.find(" to ") != std::string::npos) {
        std::vector<std::string> args;
        std::stringstream ss(cmd);
        std::string temp;
            while(ss >> temp) {
                if(temp != "to" && temp != "convert") args.push_back(temp);
            }
            result = convertUnit(args);
        }
        else if (cmd.find("m+") != string::npos) {
            try {
                memory += stod(cmd.substr(cmd.find("m+")+2));
                result = "Memory updated. MR: " + formatNum(memory);
            } catch(...) { result = "Error: Use format m+5"; }
        }
        // 2. MATH LOGIC (Only runs if no system command matched)
        else {
            result = evaluateMath(normalizeMath(cmd));
        }

        // 3. FINAL RESPONSE (Ensures server never crashes)
        crow::json::wvalue response;
        response["output"] = result;
        return crow::response(response);
    });

    std::cout << "Server Online at http://127.0.0.1:8080" << std::endl;
    app.port(8080).bindaddr("127.0.0.1").multithreaded().run();
}