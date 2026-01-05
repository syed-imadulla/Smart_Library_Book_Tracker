#include <iostream>
#include <vector>
#include <sstream>
#include <ctime>
#include <algorithm>
#include "httplib.h"

using namespace std;

class Book {
public:
    int id;
    string title;
    string author;
    string type;
    bool issued;
    string issuedTo;
    string dueDate;

    Book(int i, string t, string a, string ty)
        : id(i), title(t), author(a), type(ty),
          issued(false), issuedTo("-"), dueDate("-") {}
};

class Activity {
public:
    string date, book, user, action;
    Activity(string d, string b, string u, string a)
        : date(d), book(b), user(u), action(a) {}
};

class Library {
private:
    vector<Book> books;
    vector<Activity> activities;
    int totalFine = 0;

    string today() {
        time_t t = time(0);
        tm *now = localtime(&t);
        char buf[11];
        sprintf(buf, "%04d-%02d-%02d",
                now->tm_year + 1900,
                now->tm_mon + 1,
                now->tm_mday);
        return string(buf);
    }

public:
    void addBook(string title, string author, string type) {
        int id = books.size() + 1;
        books.emplace_back(id, title, author, type);
        activities.emplace_back(today(), title, "-", "Added");
    }

    string issueBook(int id, string name, string uid, string date) {
        for (auto &b : books) {
            if (b.id == id) {
                if (b.type == "reference")
                    return "Reference books cannot be issued";
                if (b.issued)
                    return "Book already issued";

                b.issued = true;
                b.issuedTo = name + " (" + uid + ")";
                b.dueDate = date;
                activities.emplace_back(today(), b.title, name, "Issued");
                return "Book issued successfully";
            }
        }
        return "Book not found";
    }

    string returnBook(int id, int daysLate) {
        for (auto &b : books) {
            if (b.id == id && b.issued) {
                b.issued = false;
                b.issuedTo = "-";
                b.dueDate = "-";

                int fine = daysLate * 5;
                totalFine += fine;
                activities.emplace_back(today(), b.title, "-", "Returned");
                return "Book returned | Fine: $" + to_string(fine);
            }
        }
        return "Invalid return";
    }

    string list(string filter) {
        stringstream ss;
        for (auto &b : books) {
            if (filter == "available" && b.issued) continue;
            if (filter == "issued" && !b.issued) continue;

            ss << b.id << " | "
               << b.title << " | "
               << b.author << " | "
               << b.type << " | "
               << (b.issued ? "Issued" : "Available") << " | "
               << b.issuedTo << " | "
               << b.dueDate << "\n";
        }
        return ss.str().empty() ? "No books\n" : ss.str();
    }

    string search(string q) {
        stringstream ss;
        if (q.empty()) return list("all");

        string queryLower = q;
        transform(queryLower.begin(), queryLower.end(), queryLower.begin(), ::tolower);

        bool found = false;
        for (auto &b : books) {
            string titleLower = b.title;
            string authorLower = b.author;
            transform(titleLower.begin(), titleLower.end(), titleLower.begin(), ::tolower);
            transform(authorLower.begin(), authorLower.end(), authorLower.begin(), ::tolower);

            if (titleLower.find(queryLower) != string::npos ||
                authorLower.find(queryLower) != string::npos) {
                found = true;
                ss << b.id << " | "
                   << b.title << " | "
                   << b.author << " | "
                   << b.type << " | "
                   << (b.issued ? "Issued" : "Available") << " | "
                   << b.issuedTo << " | "
                   << b.dueDate << "\n";
            }
        }
        return found ? ss.str() : "No books found\n";
    }

    string stats() {
        int issuedCount = 0;
        for (auto &b : books) if (b.issued) issuedCount++;

        stringstream ss;
        ss << "Total Books: " << books.size() << "\n"
           << "Issued Books: " << issuedCount << "\n"
           << "Available Books: " << books.size() - issuedCount << "\n"
           << "Total Fines: $" << totalFine << "\n";
        return ss.str();
    }

    string recentActivity() {
        stringstream ss;
        int limit = min(10, (int)activities.size());
        
        if (activities.empty()) return "No recent activity\n";

        int start = max(0, (int)activities.size() - limit);
        for (int i = activities.size() - 1; i >= start; i--) {
            ss << activities[i].date << " | "
               << activities[i].book << " | "
               << activities[i].user << " | "
               << activities[i].action << "\n";
        }
        return ss.str();
    }
};

int main() {
    Library lib;
    httplib::Server svr;

    // CORS Headers
    svr.set_pre_routing_handler([](const httplib::Request &req, httplib::Response &res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        if (req.method == "OPTIONS") {
            res.status = 200;
            return httplib::Server::HandlerResponse::Handled;
        }
        return httplib::Server::HandlerResponse::Unhandled;
    });

    // API Endpoints
    svr.Post("/add", [&](const httplib::Request &req, httplib::Response &res) {
        string title = req.get_param_value("title");
        string author = req.get_param_value("author");
        string type = req.get_param_value("type");
        
        if (title.empty() || author.empty() || type.empty()) {
            res.set_content("Error: Missing required fields", "text/plain");
            return;
        }
        
        lib.addBook(title, author, type);
        res.set_content("Book Added", "text/plain");
    });

    svr.Post("/issue", [&](const httplib::Request &req, httplib::Response &res) {
        try {
            int id = stoi(req.get_param_value("id"));
            string name = req.get_param_value("name");
            string uid = req.get_param_value("uid");
            string date = req.get_param_value("date");
            
            string result = lib.issueBook(id, name, uid, date);
            res.set_content(result, "text/plain");
        } catch (...) {
            res.set_content("Error: Invalid input", "text/plain");
        }
    });

    svr.Post("/return", [&](const httplib::Request &req, httplib::Response &res) {
        try {
            int id = stoi(req.get_param_value("id"));
            int daysLate = stoi(req.get_param_value("days"));
            
            string result = lib.returnBook(id, daysLate);
            res.set_content(result, "text/plain");
        } catch (...) {
            res.set_content("Error: Invalid input", "text/plain");
        }
    });

    svr.Get("/list", [&](const httplib::Request &req, httplib::Response &res) {
        string filter = req.has_param("filter") ? req.get_param_value("filter") : "all";
        res.set_content(lib.list(filter), "text/plain");
    });

    svr.Get("/search", [&](const httplib::Request &req, httplib::Response &res) {
        string query = req.get_param_value("q");
        res.set_content(lib.search(query), "text/plain");
    });

    svr.Get("/stats", [&](const httplib::Request &req, httplib::Response &res) {
        res.set_content(lib.stats(), "text/plain");
    });

    svr.Get("/activity", [&](const httplib::Request &req, httplib::Response &res) {
        res.set_content(lib.recentActivity(), "text/plain");
    });

    cout << "Smart Library Server running on http://localhost:8080\n";
    svr.listen("localhost", 8080);
    return 0;
}