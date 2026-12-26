<img src="web/logo.svg" width="56" alt="">

# Vaccine registration

A vaccine booking system in C++17. The same code runs as a terminal program and, compiled to WebAssembly, as a web app.

**[Try it in the browser](https://sushan-adhikari.github.io/Vaccine_Registration_System/)**

![A vaccination card with two stamped doses beside a booking form](screenshot.png)

I first wrote this in 2023 as my second-semester C++ project at Kathmandu University. That version is kept in [`legacy/`](legacy/). In December 2026 I rebuilt it, because the original only compiled with `conio.h` and had bugs worth learning from.

## What changed

| 2023 version | Now |
|---|---|
| Needs `conio.h` and files at the root of the disk (`/user/`, `/Admin/`) | Standard C++17 on Linux, macOS and Windows |
| Passwords saved as plain text, admin login `Admin` / `Admin` | Salted PBKDF2-HMAC-SHA-256, no built-in staff password |
| The username was used as a file path, so `../x` could write elsewhere | Usernames are validated and everything is in one save file |
| Stock was reduced before the booking was finished, and could go below zero | Everything is checked first, then changed together |
| Any dose could be booked at any time | Same vaccine for the primary course, minimum gaps, age limits, daily clinic capacity |
| Emergencies were a plain list | Ordered by severity, then by arrival |
| No tests | 46 checks, run with address and undefined-behaviour sanitizers |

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

```bash
make test     # build and run the tests
make          # terminal app: ./build/vaccine
make serve    # web app on http://localhost:8011 (needs Emscripten)
```

Set `VAX_STAFF_PIN` before starting the terminal app to use the staff menu.

## Limits

This is a learning project. The clinics are made up and the dose rules are simplified, so it is not medical advice. The web app keeps data in one browser and its staff page is open on purpose, so it is a demonstration and not a system for real patients.
