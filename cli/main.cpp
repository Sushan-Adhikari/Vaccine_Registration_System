// Terminal version. Standard C++ only, so it builds on Linux, macOS and Windows.
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>

#include "vax/registry.hpp"

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace {

const char* kSaveFile = "registry.vax";

vax::Day today() {
    using namespace std::chrono;
    return static_cast<vax::Day>(duration_cast<hours>(system_clock::now().time_since_epoch()).count() / 24);
}

std::string date(vax::Day z) {  // Howard Hinnant's civil_from_days
    z += 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    std::ostringstream o;
    o << static_cast<int>(yoe) + era * 400 + (m <= 2) << (m < 10 ? "-0" : "-") << m << (d < 10 ? "-0" : "-") << d;
    return o.str();
}

struct Quit {};

std::string ask(const std::string& prompt) {
    std::cout << prompt << ": " << std::flush;
    std::string s;
    if (!std::getline(std::cin, s)) throw Quit{};
    return s;
}

int ask_int(const std::string& prompt) {
    for (;;) {
        const auto s = ask(prompt);
        try {
            std::size_t used = 0;
            const int v = std::stoi(s, &used);
            if (used == s.size()) return v;
        } catch (const std::exception&) {
        }
        std::cout << "Enter a whole number.\n";
    }
}

std::string ask_password(const std::string& prompt) {
#ifdef _WIN32
    std::cout << prompt << ": " << std::flush;
    std::string s;
    for (int c = _getch(); c != '\r'; c = _getch()) {
        if (c == '\b') {
            if (!s.empty()) s.pop_back();
        } else {
            s += static_cast<char>(c);
        }
    }
    std::cout << "\n";
    return s;
#else
    termios before{};
    const bool tty = tcgetattr(STDIN_FILENO, &before) == 0;
    if (tty) {
        termios hidden = before;
        hidden.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &hidden);
    }
    std::string s;
    try {
        s = ask(prompt);
    } catch (...) {
        if (tty) tcsetattr(STDIN_FILENO, TCSANOW, &before);
        throw;
    }
    if (tty) tcsetattr(STDIN_FILENO, TCSANOW, &before);
    std::cout << "\n";
    return s;
#endif
}

std::string random_salt() {
    static const char* hex = "0123456789abcdef";
    std::random_device rd;
    std::string s;
    for (int i = 0; i < 32; ++i) s += hex[rd() % 16];
    return s;
}

void save(const vax::Registry& r) {
    std::ofstream out(kSaveFile, std::ios::trunc);
    out << r.save();
    if (!out) std::cerr << "Could not write " << kSaveFile << "\n";
}

void show_stock(const vax::Registry& r) {
    for (const auto& [sid, s] : r.sites()) {
        std::cout << "\n[" << sid << "] " << s.name << ", " << s.district << "\n";
        for (const auto& [vid, v] : r.vaccines()) std::cout << "    [" << vid << "] " << v.name << ": " << r.stock(sid, vid) << "\n";
    }
}

void show_doctors(const vax::Registry& r) {
    for (const auto& [id, d] : r.doctors())
        std::cout << "  [" << id << "] " << d.name << ", " << r.sites().at(d.site).name << ", " << d.phone << "\n";
}

void show_history(const vax::Registry& r, const std::string& user) {
    static const char* status[] = {"booked", "given", "cancelled"};
    for (const auto& b : r.history(user))
        std::cout << "  #" << b.id << "  " << date(b.day) << "  dose " << b.dose << "  " << r.vaccines().at(b.vaccine).name
                  << " at " << r.sites().at(b.site).name << "  (" << status[static_cast<int>(b.status)] << ")\n";
}

void user_menu(vax::Registry& r, const std::string& user) {
    for (;;) {
        std::cout << "\nSigned in as " << r.person(user).name << "\n1 Stock by site   2 Book   3 My bookings   4 Cancel a booking   5 Contact a doctor   0 Sign out\n";
        try {
            switch (ask_int("Choose")) {
                case 1: show_stock(r); break;
                case 2: {
                    const auto e = r.eligibility(user, today());
                    if (!e.ok) throw vax::Error(e.reason);
                    std::cout << "Next is dose " << e.dose << ", from " << date(e.earliest) << "\n";
                    show_stock(r);
                    const int site = ask_int("Site number"), vaccine = ask_int("Vaccine number");
                    const int id = r.book(user, vaccine, site, e.earliest, today());
                    std::cout << "Booked #" << id << " for " << date(r.bookings().at(id).day) << "\n";
                    break;
                }
                case 3: show_history(r, user); break;
                case 4: {
                    const int id = ask_int("Booking number");
                    const auto it = r.bookings().find(id);
                    if (it == r.bookings().end() || it->second.username != user) throw vax::Error("That is not your booking");
                    r.cancel(id);
                    std::cout << "Cancelled\n";
                    break;
                }
                case 5: show_doctors(r); break;
                case 0: return;
                default: std::cout << "Choose a number from the menu.\n";
            }
            save(r);
        } catch (const vax::Error& e) {
            std::cout << e.what() << "\n";
        }
    }
}

void staff_menu(vax::Registry& r) {
    for (;;) {
        std::cout << "\nStaff\n1 Stock   2 Set stock   3 Rename a site   4 Find by name   5 Find by phone\n"
                     "6 Mark a dose as given   7 Emergency queue   8 Call next emergency\n9 Doctors   10 Add a doctor   11 Edit a doctor   12 Remove a doctor   0 Back\n";
        try {
            switch (ask_int("Choose")) {
                case 1: show_stock(r); break;
                case 2: {
                    show_stock(r);
                    const int s = ask_int("Site number"), v = ask_int("Vaccine number"), n = ask_int("New count");
                    r.set_stock(s, v, n);
                    break;
                }
                case 3: {
                    const int s = ask_int("Site number");
                    r.rename_site(s, ask("New name"));
                    break;
                }
                case 4:
                    for (const auto& u : r.find_by_name(ask("Name starts with"))) {
                        std::cout << r.person(u).name << " (" << u << ", " << r.person(u).phone << ")\n";
                        show_history(r, u);
                    }
                    break;
                case 5: {
                    const auto u = r.find_by_phone(ask("Phone"));
                    if (u.empty()) throw vax::Error("Nobody has that phone number");
                    std::cout << r.person(u).name << " (" << u << ")\n";
                    show_history(r, u);
                    break;
                }
                case 6: r.mark_given(ask_int("Booking number"), today()); break;
                case 7:
                    for (const auto& e : r.emergency_queue()) std::cout << "  severity " << e.severity << "  " << e.name << "  " << e.reason << "\n";
                    break;
                case 8: std::cout << "Call " << r.next_emergency().name << "\n"; break;
                case 9: show_doctors(r); break;
                case 10: {
                    show_stock(r);
                    const int s = ask_int("Site number");
                    const auto name = ask("Name");
                    r.add_doctor({0, name, ask("Phone"), s});
                    break;
                }
                case 11: {
                    show_doctors(r);
                    const int id = ask_int("Doctor number");
                    const auto name = ask("Name");
                    r.edit_doctor(id, name, ask("Phone"));
                    break;
                }
                case 12: show_doctors(r); r.remove_doctor(ask_int("Doctor number")); break;
                case 0: return;
                default: std::cout << "Choose a number from the menu.\n";
            }
            save(r);
        } catch (const vax::Error& e) {
            std::cout << e.what() << "\n";
        }
    }
}

}  // namespace

int main() {
    vax::Registry r;
    try {
        std::ifstream in(kSaveFile);
        std::stringstream text;
        text << in.rdbuf();
        r = in ? vax::Registry::load(text.str()) : vax::demo_registry();
    } catch (const vax::Error& e) {
        std::cerr << kSaveFile << ": " << e.what() << "\nMove the file away to start fresh.\n";
        return 1;
    }

    try {
        for (;;) {
            std::cout << "\nVaccine registration\n1 Sign in   2 Create an account   3 Report an emergency   4 Staff   0 Quit\n";
            try {
                switch (ask_int("Choose")) {
                    case 1: {
                        const auto user = ask("Username");
                        if (!r.check_password(user, ask_password("Password"))) throw vax::Error("Wrong username or password");
                        user_menu(r, user);
                        break;
                    }
                    case 2: {
                        vax::Person p;
                        p.name = ask("Full name");
                        p.age = ask_int("Age");
                        p.gender = ask("Gender (optional)");
                        p.location = ask("Where you live");
                        p.phone = ask("Phone");
                        p.username = ask("Username");
                        r.register_person(p, ask_password("Password (8 or more characters)"), random_salt());
                        save(r);
                        std::cout << "Account created. You can sign in now.\n";
                        break;
                    }
                    case 3: {
                        const auto name = ask("Patient's name"), reason = ask("What happened");
                        r.add_emergency(name, reason, ask_int("Severity, 1 to 5"));
                        save(r);
                        std::cout << "Added to the emergency queue.\n";
                        break;
                    }
                    case 4: {
                        // No built-in password: staff access has to be switched on by whoever runs the program.
                        const char* pin = std::getenv("VAX_STAFF_PIN");
                        if (!pin) throw vax::Error("Set VAX_STAFF_PIN before starting the program to use the staff menu");
                        if (ask_password("Staff PIN") != pin) throw vax::Error("Wrong PIN");
                        staff_menu(r);
                        break;
                    }
                    case 0: return 0;
                    default: std::cout << "Choose a number from the menu.\n";
                }
            } catch (const vax::Error& e) {
                std::cout << e.what() << "\n";
            }
        }
    } catch (const Quit&) {
        std::cout << "\n";
    }
    return 0;
}
