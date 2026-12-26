// A tiny self-contained test runner, so the project builds with nothing but a compiler.
#include <functional>
#include <iostream>
#include <random>

#include "vax/crypto.hpp"
#include "vax/registry.hpp"

using namespace vax;

static int failures = 0, checks = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        ++checks;                                                                \
        if (!(cond)) {                                                           \
            ++failures;                                                          \
            std::cerr << "  FAILED " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
        }                                                                        \
    } while (0)

static bool throws(const std::function<void()>& f, const std::string& part = "") {
    try {
        f();
    } catch (const Error& e) {
        return std::string(e.what()).find(part) != std::string::npos;
    }
    return false;
}

static constexpr Day T = 20000;

static void add(Registry& r, const std::string& u, int age = 30, const std::string& name = "Asha Rai") {
    static int phone = 9800000;
    r.register_person({u, name, "Female", "Dhulikhel", std::to_string(phone++), age, "", ""}, "correct horse", "saltsalt");
}

static void test_crypto() {
    using namespace crypto;
    CHECK(to_hex(sha256("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(to_hex(sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(to_hex(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(to_hex(hmac_sha256("Jefe", "what do ya want for nothing?")) ==  // RFC 4231, case 2
          "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    CHECK(to_hex(pbkdf2("password", "salt", 1)) == "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
    CHECK(to_hex(pbkdf2("password", "salt", 4096)) == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
}

static void test_accounts() {
    auto r = demo_registry(10);
    add(r, "asha");
    CHECK(r.check_password("asha", "correct horse"));
    CHECK(!r.check_password("asha", "Correct horse"));
    CHECK(!r.check_password("nobody", "correct horse"));
    CHECK(r.save().find("correct horse") == std::string::npos);
    CHECK(throws([&] { add(r, "asha"); }, "taken"));
    CHECK(throws([&] { add(r, "../../etc/passwd"); }, "Usernames"));  // the original used this as a path
    CHECK(throws([&] { r.register_person({"short", "A", "", "", "9811111", 20, "", ""}, "1234567", "saltsalt"); }, "8 characters"));
    CHECK(throws([&] { r.register_person({"noage", "A", "", "", "9811111", 200, "", ""}, "12345678", "saltsalt"); }, "Age"));
    CHECK(throws([&] { r.register_person({"nophone", "A", "", "", "abcdefgh", 20, "", ""}, "12345678", "saltsalt"); }, "phone"));
}

static void test_booking_rules() {
    auto r = demo_registry(10);
    const int az = 1, pf = 3, cs = 4, dhulikhel = 6, patan = 7;
    add(r, "asha");
    add(r, "teen", 14);

    CHECK(throws([&] { r.book("teen", az, dhulikhel, T, T); }, "ages 18"));
    CHECK(throws([&] { r.book("asha", pf, dhulikhel, T, T); }, "out of stock"));

    const int before = r.stock(dhulikhel, az);
    const int b1 = r.book("asha", az, dhulikhel, T, T);
    CHECK(r.stock(dhulikhel, az) == before - 1);
    CHECK(throws([&] { r.book("asha", az, dhulikhel, T, T); }, "already have"));
    r.cancel(b1);
    CHECK(r.stock(dhulikhel, az) == before);
    CHECK(throws([&] { r.cancel(b1); }, "open booking"));

    const int b2 = r.book("asha", az, dhulikhel, T + 3, T);
    CHECK(throws([&] { r.mark_given(b2, T); }, "later date"));
    r.mark_given(b2, T + 3);
    auto e = r.eligibility("asha", T + 4);
    CHECK(e.ok && e.dose == 2 && e.vaccine == az && e.earliest == T + 3 + 56);
    CHECK(throws([&] { r.book("asha", cs, dhulikhel, T + 90, T + 4); }, "same as dose 1"));

    const int b3 = r.book("asha", az, patan, T + 4, T + 4);  // asks too early, gets the first legal day
    CHECK(r.bookings().at(b3).day == T + 59);
    r.mark_given(b3, T + 60);
    e = r.eligibility("asha", T + 61);
    CHECK(e.ok && e.dose == 3 && e.vaccine == 0 && e.earliest == T + 60 + Registry::kBoosterGapDays);
    const int b4 = r.book("asha", cs, dhulikhel, T + 61, T + 61);  // boosters may differ
    r.mark_given(b4, r.bookings().at(b4).day);
    CHECK(!r.eligibility("asha", T + 900).ok);
}

static void test_capacity() {
    auto r = demo_registry(10);
    for (int i = 0; i < 7; ++i) {
        add(r, "user" + std::to_string(i));
        r.book("user" + std::to_string(i), 1, 6, T, T);
    }
    int on_first = 0, on_second = 0;
    for (const auto& [id, b] : r.bookings()) (b.day == T ? on_first : on_second)++;
    CHECK(on_first == 6 && on_second == 1);  // Dhulikhel sees six people a day
}

static void test_emergencies() {
    auto r = demo_registry(10);
    r.add_emergency("first mild", "", 2);
    r.add_emergency("severe", "", 5);
    r.add_emergency("second mild", "", 2);
    CHECK(r.next_emergency().name == "severe");
    CHECK(r.next_emergency().name == "first mild");
    CHECK(r.next_emergency().name == "second mild");
    CHECK(throws([&] { r.next_emergency(); }, "empty"));
}

static void test_search() {
    auto r = demo_registry(10);
    add(r, "one", 30, "Bimala Thapa");
    add(r, "two", 30, "Bimal Karki");
    add(r, "three", 30, "Suresh Lama");
    CHECK(r.find_by_name("bimal").size() == 2);
    CHECK(r.find_by_name("BIMALA").size() == 1);
    CHECK(r.find_by_name("x").empty());
    CHECK(r.find_by_phone(r.person("three").phone) == "three");
    CHECK(r.find_by_phone("0").empty());
}

static void test_doctors() {
    auto r = demo_registry(10);
    const int site = r.sites().begin()->first, before = static_cast<int>(r.doctors().size());
    const int id = r.add_doctor({0, "  Dr. Maya Gurung ", "01-000-0199", site});
    CHECK(r.doctors().at(id).name == "Dr. Maya Gurung" && r.doctors().at(id).site == site);
    CHECK(throws([&] { r.add_doctor({0, "Dr. Nobody", "01-000-0198", 999}); }, "Unknown vaccination site"));
    CHECK(throws([&] { r.add_doctor({0, "Dr. Nobody", "call me", site}); }, "valid phone"));
    CHECK(throws([&] { r.edit_doctor(id, " ", "01-000-0198"); }, "name"));
    CHECK(static_cast<int>(r.doctors().size()) == before + 1);
    r.edit_doctor(id, "Dr. Maya\tGurung", "01-000-0197");
    CHECK(Registry::load(r.save()).doctors().at(id).phone == "01-000-0197" && Registry::load(r.save()).save() == r.save());
    r.remove_doctor(id);
    CHECK(throws([&] { r.remove_doctor(id); }, "Unknown doctor"));
}

static void test_save_and_load() {
    auto r = demo_registry(10);
    add(r, "tabby", 40, "Tab\tand\nnewline \\ name");
    r.book("tabby", 1, 6, T, T);
    r.add_emergency("x", "fever", 4);
    const auto text = r.save();
    auto back = Registry::load(text);
    CHECK(back.save() == text);
    CHECK(back.person("tabby").name == "Tab\tand\nnewline \\ name");
    CHECK(back.check_password("tabby", "correct horse"));
    CHECK(throws([] { Registry::load(""); }, "empty"));
    CHECK(throws([] { Registry::load("hello"); }, "version 1"));
    CHECK(throws([] { Registry::load("vax\t1\t10\t5\nstock\t1\t1\tlots\n"); }));
}

// Random operations must never break the books: stock + live bookings is constant.
static void test_invariants() {
    std::mt19937 rng(7);
    auto r = demo_registry(1);
    for (int i = 0; i < 40; ++i) add(r, "person" + std::to_string(i), 10 + i);
    const auto total = [&] {
        int n = 0;
        for (const auto& [s, _] : r.sites())
            for (const auto& [v, __] : r.vaccines()) n += r.stock(s, v);
        for (const auto& [id, b] : r.bookings()) n += b.status != Status::Cancelled;
        return n;
    };
    const int start = total();
    Day today = T;
    bool conserved = true, capacity = true;
    for (int step = 0; step < 4000; ++step) {
        today += rng() % 20 == 0;
        try {
            const int op = static_cast<int>(rng() % 3);
            if (op == 0) r.book("person" + std::to_string(rng() % 40), 1 + static_cast<int>(rng() % 5), 6 + static_cast<int>(rng() % 3), today, today);
            else if (!r.bookings().empty()) {
                auto it = r.bookings().begin();
                std::advance(it, static_cast<long>(rng() % r.bookings().size()));
                if (op == 1) r.cancel(it->first);
                else r.mark_given(it->first, today);
            }
        } catch (const Error&) {
        }
        conserved = conserved && total() == start;
        std::map<std::pair<int, Day>, int> booked;
        for (const auto& [id, b] : r.bookings())
            if (b.status == Status::Booked) ++booked[{b.site, b.day}];
        for (const auto& [k, n] : booked) capacity = capacity && n <= r.sites().at(k.first).daily_capacity;
    }
    CHECK(conserved);
    CHECK(capacity);
    CHECK(Registry::load(r.save()).save() == r.save());
}

int main() {
    test_crypto();
    test_accounts();
    test_booking_rules();
    test_capacity();
    test_emergencies();
    test_search();
    test_doctors();
    test_save_and_load();
    test_invariants();
    std::cout << checks - failures << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
