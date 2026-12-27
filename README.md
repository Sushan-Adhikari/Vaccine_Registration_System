<img src="web/logo.svg" width="56" alt="">

# Vaccine registration

A vaccine booking system in C++17. The same code runs as a terminal program and, compiled to WebAssembly, as a web app.

**[Try it in the browser](https://sushan-adhikari.github.io/Vaccine_Registration_System/)**

![A vaccination card with one stamped dose beside the booking page](screenshot.png)

I first wrote this in 2023 as my second-semester C++ project at Kathmandu University. That version is kept in [`legacy/`](legacy/). In December 2026 I rebuilt it, because the original only compiled with `conio.h` and had bugs worth learning from.

## How to use it

1. Press **Try it with a sample card**, or fill in a new card. Made-up details are fine, because everything stays in your browser.
2. Choose a vaccine and a clinic, then press **Book**. The doctors you can call are listed below. The first free day is picked for you, with the right gap after the last dose.
3. Press **Go to the appointment**, then **Get the dose**. The page moves to that day and stamps your card.
4. Open **Clinic desk** to change the stock, rename a clinic, edit the doctors people can call, see who is booked or find a person by name or phone. If a clinic has no stock, nobody can book there.
5. Open **Emergencies** to add cases and call the most severe one first.
6. **[How it works](https://sushan-adhikari.github.io/Vaccine_Registration_System/#how)** shows the checks before a booking, the first free day, the queue, the search and the password scrambling, all calculated by the C++ code.

![The clinic desk, with stock for each clinic and upcoming appointments](screenshot-desk.png)

## What changed

| 2023 version | Now |
|---|---|
| Needs `conio.h` and files at the root of the disk (`/user/`, `/Admin/`) | Standard C++17 on Linux, macOS and Windows |
| Passwords saved as plain text, admin login `Admin` / `Admin` | Salted PBKDF2-HMAC-SHA-256, no built-in staff password |
| The username was used as a file path, so `../x` could write elsewhere | Usernames are validated and everything is in one save file |
| Stock was reduced before the booking was finished, and could go below zero | Everything is checked first, then changed together |
| Any dose could be booked at any time | Same vaccine for the primary course, minimum gaps, age limits, daily clinic capacity |
| Emergencies were a plain list | Ordered by severity, then by arrival |
| No tests | 53 checks, run with address and undefined-behaviour sanitizers |

## How it is built

- `include/vax`, `src`: the rules, with no input or output. Both apps use it.
- `cli`: the terminal app.
- `wasm`, `web`: the browser app. JavaScript only draws the page.
- `tests`: SHA-256, HMAC and PBKDF2 against published vectors, the booking rules, and 4,000 random operations that must never lose a dose or overfill a clinic.

| Operation | Structure | Cost |
|---|---|---|
| Find by start of name | ordered multimap | O(log n + matches) |
| Find by phone | hash map | O(1) on average |
| Next emergency | ordered map on (severity, arrival) | O(log n) |
| First free day at a clinic | bookings counted per clinic and day | O(days checked · log n) |

## Run it

You need a C++17 compiler and Make. The web app also needs [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) (`brew install emscripten` on a Mac) and Python 3 to serve it.

```bash
git clone https://github.com/Sushan-Adhikari/Vaccine_Registration_System.git
cd Vaccine_Registration_System
make test     # build and run the tests, which should end with "53 of 53 checks passed"
make && ./build/vaccine   # the terminal app
make serve    # the web app on http://localhost:8011
```

GitHub Actions runs the tests and publishes the page on every push.

Set `VAX_STAFF_PIN` before starting the terminal app to use the staff menu.

## Limits

This is a learning project. The clinics are made up and the dose rules are simplified, so it is not medical advice. The web app keeps data in one browser and its staff page is open on purpose, so it is a demonstration and not a system for real patients.
