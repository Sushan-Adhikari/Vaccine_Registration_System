// Thin adapter between the C++ registry and JavaScript.
// Failures come back as {ok: false, error} instead of C++ exceptions crossing the boundary.
#include <emscripten/bind.h>
#include <emscripten/val.h>

#include "vax/registry.hpp"

using emscripten::val;

namespace {

vax::Registry reg = vax::demo_registry();

template <class F>
val guarded(F f) {
    val out = val::object();
    try {
        out.set("value", f());
        out.set("ok", true);
    } catch (const std::exception& e) {
        out.set("ok", false);
        out.set("error", std::string(e.what()));
    }
    return out;
}

val person_js(const std::string& u) {
    const auto& p = reg.person(u);
    val o = val::object();
    o.set("username", p.username);
    o.set("name", p.name);
    o.set("age", p.age);
    o.set("gender", p.gender);
    o.set("location", p.location);
    o.set("phone", p.phone);
    return o;
}

val booking_js(const vax::Booking& b) {
    static const char* status[] = {"booked", "given", "cancelled"};
    val o = val::object();
    o.set("id", b.id);
    o.set("username", b.username);
    o.set("name", reg.person(b.username).name);
    o.set("vaccine", reg.vaccines().at(b.vaccine).name);
    o.set("site", reg.sites().at(b.site).name);
    o.set("siteId", b.site);
    o.set("dose", b.dose);
    o.set("day", b.day);
    o.set("status", std::string(status[static_cast<int>(b.status)]));
    return o;
}

val reset() { return guarded([] { reg = vax::demo_registry(); return val(true); }); }
val load(const std::string& text) { return guarded([&] { reg = vax::Registry::load(text); return val(true); }); }
std::string save() { return reg.save(); }

val sign_up(const std::string& username, const std::string& name, int age, const std::string& gender,
            const std::string& location, const std::string& phone, const std::string& password, const std::string& salt) {
    return guarded([&] {
        reg.register_person({username, name, gender, location, phone, age, "", ""}, password, salt);
        return person_js(username);
    });
}

val sign_in(const std::string& username, const std::string& password) {
    return guarded([&] {
        if (!reg.check_password(username, password)) throw vax::Error("Wrong username or password");
        return person_js(username);
    });
}

val catalogue() {
    val out = val::object(), sites = val::array(), vaccines = val::array(), doctors = val::array();
    for (const auto& [id, v] : reg.vaccines()) {
        val o = val::object();
        o.set("id", id);
        o.set("name", v.name);
        o.set("doses", v.doses);
        o.set("gapDays", v.gap_days);
        o.set("minAge", v.min_age);
        vaccines.call<void>("push", o);
    }
    for (const auto& [id, s] : reg.sites()) {
        val o = val::object(), stock = val::object();
        o.set("id", id);
        o.set("name", s.name);
        o.set("district", s.district);
        o.set("capacity", s.daily_capacity);
        for (const auto& [vid, v] : reg.vaccines()) stock.set(vid, reg.stock(id, vid));
        o.set("stock", stock);
        sites.call<void>("push", o);
    }
    for (const auto& [id, d] : reg.doctors()) {
        val o = val::object();
        o.set("id", id);
        o.set("name", d.name);
        o.set("phone", d.phone);
        o.set("site", d.site);
        doctors.call<void>("push", o);
    }
    out.set("doctors", doctors);
    out.set("vaccines", vaccines);
    out.set("sites", sites);
    return out;
}

val eligibility(const std::string& u, int today) {
    return guarded([&] {
        const auto e = reg.eligibility(u, today);
        val o = val::object();
        o.set("ok", e.ok);
        o.set("dose", e.dose);
        o.set("vaccine", e.vaccine);
        o.set("earliest", e.earliest);
        o.set("reason", e.reason);
        return o;
    });
}

val book(const std::string& u, int vaccine, int site, int wanted, int today) {
    return guarded([&] { return booking_js(reg.bookings().at(reg.book(u, vaccine, site, wanted, today))); });
}
val cancel(int id) { return guarded([&] { reg.cancel(id); return val(true); }); }
val mark_given(int id, int today) { return guarded([&] { reg.mark_given(id, today); return val(true); }); }
val set_stock(int site, int vaccine, int n) { return guarded([&] { reg.set_stock(site, vaccine, n); return val(true); }); }

val rename_site(int site, const std::string& name) { return guarded([&] { reg.rename_site(site, name); return val(true); }); }
val add_doctor(const std::string& n, const std::string& p, int site) { return guarded([&] { return val(reg.add_doctor({0, n, p, site})); }); }
val edit_doctor(int id, const std::string& n, const std::string& p) { return guarded([&] { reg.edit_doctor(id, n, p); return val(true); }); }
val remove_doctor(int id) { return guarded([&] { reg.remove_doctor(id); return val(true); }); }

val history(const std::string& u) {
    val out = val::array();
    for (const auto& b : reg.history(u)) out.call<void>("push", booking_js(b));
    return out;
}
val bookings() {
    val out = val::array();
    for (const auto& [id, b] : reg.bookings()) out.call<void>("push", booking_js(b));
    return out;
}

val search(const std::string& q) {
    val out = val::array();
    const auto by_phone = reg.find_by_phone(q);
    if (!by_phone.empty()) out.call<void>("push", person_js(by_phone));
    else for (const auto& u : reg.find_by_name(q)) out.call<void>("push", person_js(u));
    return out;
}

val add_emergency(const std::string& n, const std::string& r, int s) { return guarded([&] { return val(reg.add_emergency(n, r, s)); }); }
val next_emergency() { return guarded([&] { return val(reg.next_emergency().name); }); }
val emergencies() {
    val out = val::array();
    for (const auto& e : reg.emergency_queue()) {
        val o = val::object();
        o.set("id", e.id);
        o.set("name", e.name);
        o.set("reason", e.reason);
        o.set("severity", e.severity);
        out.call<void>("push", o);
    }
    return out;
}

}  // namespace

EMSCRIPTEN_BINDINGS(vax) {
    using emscripten::function;
    function("reset", &reset);
    function("load", &load);
    function("save", &save);
    function("signUp", &sign_up);
    function("signIn", &sign_in);
    function("catalogue", &catalogue);
    function("eligibility", &eligibility);
    function("book", &book);
    function("cancel", &cancel);
    function("markGiven", &mark_given);
    function("setStock", &set_stock);
    function("renameSite", &rename_site);
    function("addDoctor", &add_doctor);
    function("editDoctor", &edit_doctor);
    function("removeDoctor", &remove_doctor);
    function("history", &history);
    function("bookings", &bookings);
    function("search", &search);
    function("addEmergency", &add_emergency);
    function("nextEmergency", &next_emergency);
    function("emergencies", &emergencies);
}
