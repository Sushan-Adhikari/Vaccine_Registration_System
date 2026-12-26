#include "vax/registry.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

#include "vax/crypto.hpp"

namespace vax {
namespace {

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// Usernames become keys in the save file and, in the original program, file names.
bool valid_username(const std::string& u) {
    return u.size() >= 3 && u.size() <= 32 && std::all_of(u.begin(), u.end(), [](unsigned char c) {
               return std::isalnum(c) || c == '_' || c == '.' || c == '-';
           });
}

bool valid_phone(const std::string& p) {
    return p.size() >= 7 && std::all_of(p.begin(), p.end(), [](unsigned char c) {
               return std::isdigit(c) || c == '+' || c == '-' || c == ' ';
           });
}

std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '\\') o += "\\\\";
        else if (c == '\t') o += "\\t";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else o += c;
    }
    return o;
}

std::string unesc(const std::string& s) {
    std::string o;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) {
            o += s[i];
            continue;
        }
        const char c = s[++i];
        o += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
    }
    return o;
}

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> f;
    std::size_t start = 0, tab;
    while ((tab = line.find('\t', start)) != std::string::npos) {
        f.push_back(unesc(line.substr(start, tab - start)));
        start = tab + 1;
    }
    f.push_back(unesc(line.substr(start)));
    return f;
}

int to_int(const std::string& s) {
    std::size_t used = 0;
    int v = 0;
    try {
        v = std::stoi(s, &used);
    } catch (const std::exception&) {
        used = 0;
    }
    if (used == 0 || used != s.size()) throw Error("Save file is damaged: expected a number, found \"" + s + "\"");
    return v;
}

}  // namespace

// ---------------------------------------------------------------- accounts

void Registry::register_person(Person p, const std::string& password, const std::string& salt) {
    p.name = trim(p.name);
    p.phone = trim(p.phone);
    if (!valid_username(p.username))
        throw Error("Usernames need 3 to 32 letters, digits, dots, dashes or underscores");
    if (people_.count(p.username)) throw Error("That username is taken");
    if (p.name.empty()) throw Error("Enter a full name");
    if (p.age < 0 || p.age > 120) throw Error("Age must be between 0 and 120");
    if (!valid_phone(p.phone)) throw Error("Enter a valid phone number");
    if (by_phone_.count(p.phone)) throw Error("That phone number is already registered");
    if (password.size() < 8) throw Error("Passwords need at least 8 characters");
    if (salt.size() < 8) throw Error("Salt is too short");
    p.salt = salt;
    p.hash = crypto::to_hex(crypto::pbkdf2(password, salt, iterations_));
    index(p);
    people_.emplace(p.username, std::move(p));
}

void Registry::index(const Person& p) {
    by_name_.emplace(lower(p.name), p.username);
    by_phone_[p.phone] = p.username;
}

bool Registry::check_password(const std::string& username, const std::string& password) const {
    const auto it = people_.find(username);
    if (it == people_.end()) return false;
    return crypto::constant_time_equal(crypto::to_hex(crypto::pbkdf2(password, it->second.salt, iterations_)),
                                       it->second.hash);
}

const Person& Registry::person(const std::string& username) const {
    const auto it = people_.find(username);
    if (it == people_.end()) throw Error("No account named \"" + username + "\"");
    return it->second;
}

// ---------------------------------------------------------------- catalogue

const Vaccine& Registry::vaccine_at(int id) const {
    const auto it = vaccines_.find(id);
    if (it == vaccines_.end()) throw Error("Unknown vaccine");
    return it->second;
}

const Site& Registry::site_at(int id) const {
    const auto it = sites_.find(id);
    if (it == sites_.end()) throw Error("Unknown vaccination site");
    return it->second;
}

int Registry::add_vaccine(Vaccine v) {
    if (trim(v.name).empty()) throw Error("Enter a vaccine name");
    if (v.doses < 1 || v.gap_days < 0 || v.min_age < 0) throw Error("Vaccine rules cannot be negative");
    v.id = next_id_++;
    const int id = v.id;
    vaccines_.emplace(id, std::move(v));
    return id;
}

int Registry::add_site(Site s) {
    if (trim(s.name).empty()) throw Error("Enter a site name");
    if (s.daily_capacity < 1) throw Error("A site needs room for at least one person a day");
    s.id = next_id_++;
    const int id = s.id;
    sites_.emplace(id, std::move(s));
    return id;
}

void Registry::rename_site(int site, const std::string& name) {
    site_at(site);
    if (trim(name).empty()) throw Error("Enter a site name");
    sites_[site].name = trim(name);
}

void Registry::set_stock(int site, int vaccine, int count) {
    site_at(site);
    vaccine_at(vaccine);
    if (count < 0) throw Error("Stock cannot be negative");
    stock_[{site, vaccine}] = count;
}

int Registry::stock(int site, int vaccine) const {
    const auto it = stock_.find({site, vaccine});
    return it == stock_.end() ? 0 : it->second;
}

// ---------------------------------------------------------------- doctors

int Registry::add_doctor(Doctor d) {
    site_at(d.site);
    d.id = next_id_;
    doctors_[d.id] = d;
    try {
        edit_doctor(d.id, d.name, d.phone);
    } catch (...) {
        doctors_.erase(d.id);
        throw;
    }
    return next_id_++;
}

void Registry::edit_doctor(int id, const std::string& name, const std::string& phone) {
    const auto it = doctors_.find(id);
    if (it == doctors_.end()) throw Error("Unknown doctor");
    if (trim(name).empty()) throw Error("Enter the doctor's name");
    if (!valid_phone(trim(phone))) throw Error("Enter a valid phone number");
    it->second.name = trim(name);
    it->second.phone = trim(phone);
}

void Registry::remove_doctor(int id) {
    if (doctors_.erase(id) == 0) throw Error("Unknown doctor");
}

// ---------------------------------------------------------------- booking

std::vector<Booking> Registry::history(const std::string& username) const {
    std::vector<Booking> out;
    for (const auto& [id, b] : bookings_)
        if (b.username == username) out.push_back(b);
    return out;
}

Eligibility Registry::eligibility(const std::string& username, Day today) const {
    person(username);
    Eligibility e;
    e.earliest = today;
    int given = 0, primary = 0;
    Day last = 0;
    for (const auto& b : history(username)) {
        if (b.status == Status::Booked) {
            e.dose = b.dose;
            e.vaccine = b.vaccine;
            e.reason = "You already have a booking. Cancel it first to change it.";
            return e;
        }
        if (b.status == Status::Given) {
            if (given++ == 0) primary = b.vaccine;
            last = std::max(last, b.day);
        }
    }
    e.dose = given + 1;
    if (given == 0) {
        e.ok = true;
        return e;
    }
    const auto& course = vaccine_at(primary);
    if (given < course.doses) {
        e.vaccine = primary;  // a primary course is never mixed
        e.earliest = std::max(today, last + course.gap_days);
        e.ok = true;
    } else if (given == course.doses) {
        e.earliest = std::max(today, last + kBoosterGapDays);
        e.ok = true;
    } else {
        e.reason = "Your course and booster are complete.";
    }
    return e;
}

Day Registry::first_free_day(int site, Day from) const {
    const auto& s = site_at(site);
    for (Day d = from; d < from + kSearchHorizonDays; ++d) {
        const auto it = load_.find({site, d});
        if (it == load_.end() || it->second < s.daily_capacity) return d;
    }
    throw Error(s.name + " is full for the next " + std::to_string(kSearchHorizonDays) + " days");
}

int Registry::book(const std::string& username, int vaccine, int site, Day wanted, Day today) {
    const auto& v = vaccine_at(vaccine);
    const auto& s = site_at(site);
    const auto e = eligibility(username, today);
    if (!e.ok) throw Error(e.reason);
    if (person(username).age < v.min_age)
        throw Error(v.name + " is for ages " + std::to_string(v.min_age) + " and over");
    if (e.vaccine != 0 && e.vaccine != vaccine)
        throw Error("Dose " + std::to_string(e.dose) + " must be " + vaccine_at(e.vaccine).name + ", the same as dose 1");
    if (stock(site, vaccine) == 0) throw Error(v.name + " is out of stock at " + s.name);

    // Everything is validated before anything changes, so a failure never leaves stock half-updated.
    const Day day = first_free_day(site, std::max(wanted, e.earliest));
    const int id = next_id_++;
    bookings_.emplace(id, Booking{id, username, vaccine, site, e.dose, day, Status::Booked});
    --stock_[{site, vaccine}];
    ++load_[{site, day}];
    return id;
}

Booking& Registry::booking_at(int id) {
    const auto it = bookings_.find(id);
    if (it == bookings_.end()) throw Error("Unknown booking");
    return it->second;
}

void Registry::cancel(int booking) {
    auto& b = booking_at(booking);
    if (b.status != Status::Booked) throw Error("Only an open booking can be cancelled");
    b.status = Status::Cancelled;
    ++stock_[{b.site, b.vaccine}];
    --load_[{b.site, b.day}];
}

void Registry::mark_given(int booking, Day today) {
    auto& b = booking_at(booking);
    if (b.status != Status::Booked) throw Error("Only an open booking can be marked as given");
    if (today < b.day) throw Error("That booking is for a later date");
    --load_[{b.site, b.day}];
    b.day = today;  // the gap to the next dose runs from the day it was actually given
    ++load_[{b.site, b.day}];
    b.status = Status::Given;
}

// ---------------------------------------------------------------- emergencies

int Registry::add_emergency(const std::string& name, const std::string& reason, int severity) {
    if (trim(name).empty()) throw Error("Enter the patient's name");
    if (severity < 1 || severity > 5) throw Error("Severity runs from 1 to 5");
    const int id = next_id_++;
    emergencies_.emplace(std::make_pair(-severity, id), Emergency{id, trim(name), trim(reason), severity});
    return id;
}

Emergency Registry::next_emergency() {
    if (emergencies_.empty()) throw Error("The emergency queue is empty");
    const auto e = emergencies_.begin()->second;
    emergencies_.erase(emergencies_.begin());
    return e;
}

std::vector<Emergency> Registry::emergency_queue() const {
    std::vector<Emergency> out;
    for (const auto& [key, e] : emergencies_) out.push_back(e);
    return out;
}

// ---------------------------------------------------------------- search

std::vector<std::string> Registry::find_by_name(const std::string& prefix) const {
    const auto p = lower(trim(prefix));
    std::vector<std::string> out;
    for (auto it = by_name_.lower_bound(p); it != by_name_.end() && it->first.compare(0, p.size(), p) == 0; ++it)
        out.push_back(it->second);
    return out;
}

std::string Registry::find_by_phone(const std::string& phone) const {
    const auto it = by_phone_.find(trim(phone));
    return it == by_phone_.end() ? "" : it->second;
}

std::vector<std::string> Registry::usernames() const {
    std::vector<std::string> out;
    for (const auto& [u, p] : people_) out.push_back(u);
    return out;
}

// ---------------------------------------------------------------- persistence

std::string Registry::save() const {
    std::ostringstream o;
    o << "vax\t1\t" << iterations_ << '\t' << next_id_ << '\n';
    for (const auto& [id, v] : vaccines_)
        o << "vaccine\t" << id << '\t' << esc(v.name) << '\t' << v.doses << '\t' << v.gap_days << '\t' << v.min_age << '\n';
    for (const auto& [id, s] : sites_)
        o << "site\t" << id << '\t' << esc(s.name) << '\t' << esc(s.district) << '\t' << s.daily_capacity << '\n';
    for (const auto& [id, d] : doctors_)
        o << "doctor\t" << id << '\t' << esc(d.name) << '\t' << esc(d.phone) << '\t' << d.site << '\n';
    for (const auto& [k, n] : stock_) o << "stock\t" << k.first << '\t' << k.second << '\t' << n << '\n';
    for (const auto& [u, p] : people_)
        o << "person\t" << u << '\t' << esc(p.name) << '\t' << esc(p.gender) << '\t' << esc(p.location) << '\t'
          << esc(p.phone) << '\t' << p.age << '\t' << esc(p.salt) << '\t' << p.hash << '\n';
    for (const auto& [id, b] : bookings_)
        o << "booking\t" << id << '\t' << b.username << '\t' << b.vaccine << '\t' << b.site << '\t' << b.dose << '\t'
          << b.day << '\t' << static_cast<int>(b.status) << '\n';
    for (const auto& [k, e] : emergencies_)
        o << "emergency\t" << e.id << '\t' << esc(e.name) << '\t' << esc(e.reason) << '\t' << e.severity << '\n';
    return o.str();
}

Registry Registry::load(const std::string& text, unsigned iterations) {
    Registry r(iterations);
    std::istringstream in(text);
    std::string line;
    bool header = false;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const auto f = split(line);
        const auto need = [&](std::size_t n) {
            if (f.size() != n) throw Error("Save file is damaged near \"" + f[0] + "\"");
        };
        if (!header) {
            if (f[0] != "vax" || f.size() != 4 || f[1] != "1") throw Error("Not a version 1 save file");
            r.iterations_ = static_cast<unsigned>(to_int(f[2]));
            r.next_id_ = to_int(f[3]);
            header = true;
        } else if (f[0] == "vaccine") {
            need(6);
            const int id = to_int(f[1]);
            r.vaccines_[id] = {id, f[2], to_int(f[3]), to_int(f[4]), to_int(f[5])};
        } else if (f[0] == "site") {
            need(5);
            const int id = to_int(f[1]);
            r.sites_[id] = {id, f[2], f[3], to_int(f[4])};
        } else if (f[0] == "doctor") {
            need(5);
            const int id = to_int(f[1]);
            r.doctors_[id] = {id, f[2], f[3], r.site_at(to_int(f[4])).id};
        } else if (f[0] == "stock") {
            need(4);
            r.set_stock(to_int(f[1]), to_int(f[2]), to_int(f[3]));
        } else if (f[0] == "person") {
            need(9);
            Person p{f[1], f[2], f[3], f[4], f[5], to_int(f[6]), f[7], f[8]};
            r.index(p);
            r.people_.emplace(p.username, p);
        } else if (f[0] == "booking") {
            need(8);
            const int status = to_int(f[7]);
            if (status < 0 || status > 2) throw Error("Save file is damaged near \"booking\"");
            Booking b{to_int(f[1]), f[2], to_int(f[3]), to_int(f[4]), to_int(f[5]), to_int(f[6]), static_cast<Status>(status)};
            r.person(b.username);
            r.vaccine_at(b.vaccine);
            r.site_at(b.site);
            if (b.status != Status::Cancelled) ++r.load_[{b.site, b.day}];
            r.bookings_[b.id] = b;
        } else if (f[0] == "emergency") {
            need(5);
            const Emergency e{to_int(f[1]), f[2], f[3], to_int(f[4])};
            r.emergencies_[{-e.severity, e.id}] = e;
        } else {
            throw Error("Save file has an unknown record \"" + f[0] + "\"");
        }
    }
    if (!header) throw Error("Save file is empty");
    return r;
}

// Vaccines and counts follow the original project's data files.
Registry demo_registry(unsigned iterations) {
    Registry r(iterations);
    const int az = r.add_vaccine({0, "AstraZeneca", 2, 56, 18});
    const int jj = r.add_vaccine({0, "Johnson & Johnson", 1, 0, 18});
    const int pf = r.add_vaccine({0, "Pfizer", 2, 21, 12});
    const int cs = r.add_vaccine({0, "Covishield", 2, 84, 18});
    const int vc = r.add_vaccine({0, "Vero Cell", 2, 28, 18});
    const int a = r.add_site({0, "Dhulikhel clinic", "Kavrepalanchok", 6});
    const int b = r.add_site({0, "Patan clinic", "Lalitpur", 8});
    const int c = r.add_site({0, "Teku clinic", "Kathmandu", 10});
    const int counts[3][5] = {{20, 4, 0, 13, 5}, {15, 6, 1, 0, 6}, {15, 0, 0, 30, 0}};
    const int site_ids[3] = {a, b, c};
    const int vac_ids[5] = {az, jj, pf, cs, vc};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 5; ++j) r.set_stock(site_ids[i], vac_ids[j], counts[i][j]);
    // Made-up people and numbers.
    r.add_doctor({0, "Dr. Anita Karki", "01-000-0101", a});
    r.add_doctor({0, "Dr. Bishal Rai", "01-000-0102", b});
    r.add_doctor({0, "Dr. Chandani Shah", "01-000-0103", c});
    return r;
}

}  // namespace vax
