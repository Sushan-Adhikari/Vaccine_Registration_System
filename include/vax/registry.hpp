// The whole domain lives here. No I/O: the terminal app and the web app both sit on top.
#pragma once
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vax {

using Day = int;  // days since 1970-01-01

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct Vaccine {
    int id = 0;
    std::string name;
    int doses = 2;      // doses in the primary course
    int gap_days = 28;  // minimum days between primary doses
    int min_age = 18;
};

struct Site {
    int id = 0;
    std::string name;
    std::string district;
    int daily_capacity = 20;
};

struct Doctor {
    int id = 0;
    std::string name, phone;
    int site = 0;
};

struct Person {
    std::string username, name, gender, location, phone;
    int age = 0;
    std::string salt, hash;
};

enum class Status { Booked = 0, Given = 1, Cancelled = 2 };

struct Booking {
    int id = 0;
    std::string username;
    int vaccine = 0, site = 0;
    int dose = 1;  // 1..doses is the primary course, doses + 1 is a booster
    Day day = 0;
    Status status = Status::Booked;
};

struct Emergency {
    int id = 0;
    std::string name, reason;
    int severity = 3;  // 1 (can wait) to 5 (immediate)
};

// What a person may book next, and why not if they cannot.
struct Eligibility {
    bool ok = false;
    int dose = 1;
    int vaccine = 0;  // 0 means any vaccine they are old enough for
    Day earliest = 0;
    std::string reason;
};

class Registry {
public:
    static constexpr int kBoosterGapDays = 180;
    static constexpr int kSearchHorizonDays = 60;

    // `iterations` is the PBKDF2 cost; tests lower it to stay fast.
    explicit Registry(unsigned iterations = 20000) : iterations_(iterations) {}

    // Accounts
    void register_person(Person p, const std::string& password, const std::string& salt);
    bool check_password(const std::string& username, const std::string& password) const;
    const Person& person(const std::string& username) const;

    // Catalogue and stock
    int add_vaccine(Vaccine v);
    int add_site(Site s);
    void rename_site(int site, const std::string& name);
    void set_stock(int site, int vaccine, int count);
    int stock(int site, int vaccine) const;
    const std::map<int, Vaccine>& vaccines() const { return vaccines_; }
    const std::map<int, Site>& sites() const { return sites_; }

    // Doctors people can call
    int add_doctor(Doctor d);
    void edit_doctor(int id, const std::string& name, const std::string& phone);
    void remove_doctor(int id);
    const std::map<int, Doctor>& doctors() const { return doctors_; }

    // Booking
    Eligibility eligibility(const std::string& username, Day today) const;
    Day first_free_day(int site, Day from) const;
    int book(const std::string& username, int vaccine, int site, Day wanted, Day today);
    void cancel(int booking);
    void mark_given(int booking, Day today);
    const std::map<int, Booking>& bookings() const { return bookings_; }
    std::vector<Booking> history(const std::string& username) const;

    // Emergency triage: most severe first, then first come first served
    int add_emergency(const std::string& name, const std::string& reason, int severity);
    Emergency next_emergency();
    std::vector<Emergency> emergency_queue() const;

    // Search
    std::vector<std::string> find_by_name(const std::string& prefix) const;
    std::string find_by_phone(const std::string& phone) const;  // empty if none
    std::vector<std::string> usernames() const;

    // Plain-text persistence
    std::string save() const;
    static Registry load(const std::string& text, unsigned iterations = 20000);

private:
    const Vaccine& vaccine_at(int id) const;
    const Site& site_at(int id) const;
    Booking& booking_at(int id);
    void index(const Person& p);

    unsigned iterations_;
    int next_id_ = 1;
    std::map<std::string, Person> people_;
    std::map<int, Vaccine> vaccines_;
    std::map<int, Site> sites_;
    std::map<int, Doctor> doctors_;
    std::map<std::pair<int, int>, int> stock_;
    std::map<int, Booking> bookings_;
    std::map<std::pair<int, int>, Emergency> emergencies_;      // key: (-severity, id)
    std::multimap<std::string, std::string> by_name_;           // lower-cased name -> username
    std::unordered_map<std::string, std::string> by_phone_;
    std::map<std::pair<int, Day>, int> load_;                   // (site, day) -> active bookings
};

Registry demo_registry(unsigned iterations = 20000);

}  // namespace vax
