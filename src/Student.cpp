#include "../include/Student.h"
#include "../include/RegistrationManager.h"
#include "../include/Input.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cctype>
#include <iostream>
#include <vector>

using namespace {

// Reads a password. Nothing is shown on the screen on Linux/macOS; on Windows each
// typed character appears as '*' so you can see that typing works.
bool readPassword(const string& prompt, string& password) {
    cout << prompt << flush;
#ifdef _WIN32
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(input, &mode)) {
        // Real console window: read one key at a time
        password.clear();
        while (true) {
            int ch = _getch();
            if (ch == '\r' || ch == '\n') break;
            if (ch == 3 || ch == 26) {          // Ctrl+C / Ctrl+Z
                cout << '\n';
                return false;
            }
            if (ch == 0 || ch == 224) {         // arrow / function key: ignore
                _getch();
                continue;
            }
            if (ch == '\b') {                   // backspace
                if (!password.empty()) {
                    password.erase(password.size() - 1);
                    cout << "\b \b" << flush;
                }
                continue;
            }
            password += static_cast<char>(ch);
            cout << '*' << flush;
        }
        cout << '\n';
        return true;
    }
    return readLine("", password);              // input comes from a file or pipe
#else
    termios mode;
    bool hidden = false;
    if (tcgetattr(STDIN_FILENO, &mode) == 0) {
        termios noEcho = mode;
        noEcho.c_lflag &= ~ECHO;
        hidden = tcsetattr(STDIN_FILENO, TCSANOW, &noEcho) == 0;
    }
    bool read = readLine("", password);
    if (hidden) {
        tcsetattr(STDIN_FILENO, TCSANOW, &mode);
        cout << '\n';
    }
    return read;
#endif
}

string toHex(const unsigned char* bytes, size_t length) {
    const char digits[] = "0123456789abcdef";
    string result;
    for (size_t i = 0; i < length; ++i) {
        result += digits[bytes[i] >> 4];
        result += digits[bytes[i] & 15];
    }
    return result;
}

// Store the random salt followed by the PBKDF2-HMAC-SHA256 result.
string deriveHash(const string& password, string salt) {
    if (salt.empty()) {
        unsigned char random[16];
        if (RAND_bytes(random, sizeof random) != 1) return "";
        salt = toHex(random, sizeof random);
    }

    unsigned char hash[32];
    const int iterations = 600000;
    if (PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
                          reinterpret_cast<const unsigned char*>(salt.data()),
                          static_cast<int>(salt.size()), iterations, EVP_sha256(),
                          sizeof hash, hash) != 1) {
        return "";
    }
    return salt + toHex(hash, sizeof hash);
}

// Asks for a new password until it is strong enough and confirmed.
// An empty line cancels. Returns false if cancelled or input ended.
bool choosePassword(string& hash) {
    while (true) {
        string password, confirmation;
        if (!readPassword("Create password (press Enter to cancel): ", password)) return false;
        if (password.empty()) return false;

        bool upper = false, lower = false, digit = false;
        for (unsigned char ch : password) {
            upper |= std::isupper(ch) != 0;
            lower |= std::islower(ch) != 0;
            digit |= std::isdigit(ch) != 0;
        }
        if (password.size() < 8 || !upper || !lower || !digit) {
            cout << "Password rejected (you typed " << password.size() << " characters). Missing:";
            if (password.size() < 8) cout << " [at least 8 characters]";
            if (!upper) cout << " [an uppercase letter]";
            if (!lower) cout << " [a lowercase letter]";
            if (!digit) cout << " [a number]";
            cout << "\nExample: Student123\n";
            continue;
        }
        if (!readPassword("Confirm password: ", confirmation)) return false;
        if (password != confirmation) {
            cout << "Passwords do not match. Please try again.\n";
            continue;
        }
        hash = deriveHash(password, "");
        if (hash.empty()) cout << "Could not create the password.\n";
        return !hash.empty();
    }
}

// A name needs at least one letter; an email needs the form text@domain.tld
bool validName(const string& name) {
    if (!safeText(name)) return false;
    for (unsigned char ch : name) {
        if (std::isalpha(ch)) return true;
    }
    return false;
}

bool validEmail(const string& email) {
    if (!safeText(email) || email.find(' ') != string::npos) return false;
    size_t at = email.find('@');
    if (at == string::npos || at == 0 || email.find('@', at + 1) != string::npos) return false;
    size_t dot = email.rfind('.');
    return dot != string::npos && dot > at + 1 && dot + 1 < email.size();
}

// Asks up to three times for a value that passes `isValid`.
bool askValid(const string& prompt, bool (*isValid)(const string&),
              const string& errorMessage, string& value) {
    for (int attempt = 0; attempt < 3; attempt++) {
        if (!readLine(prompt, value)) return false;
        if (isValid(value)) return true;
        cout << errorMessage << "\n";
    }
    return false;
}

bool matchesPassword(const string& password, const string& saved) {
    if (password.empty() || saved.size() != 96) return false;
    string calculated = deriveHash(password, saved.substr(0, 32));
    return calculated.size() == saved.size() &&
           CRYPTO_memcmp(calculated.data(), saved.data(), saved.size()) == 0;
}

} // namespace

Student::Student() : User() {
}

Student::Student(const string& id, const string& name, const string& email, const string& hash)
    : User(id, name, email), passwordHash(hash) {
}

const string& Student::getPasswordHash() const {
    return passwordHash;
}

string Student::getStudentID() const {
    return getUserID();
}

string Student::getRole() const {
    return "Student";
}

// ------------------------------------
// LOGIN (Student ID + password)
// ------------------------------------

bool Student::login(RegistrationManager& manager) {

    string id;

    cout << "\n---- STUDENT LOGIN ----" << endl;

    if (!readLine("Enter your Student ID: ", id)) return false;

    if (id.empty() || !safeText(id)) {
        throw RegistrationException(ErrorType::InvalidInput, "Please enter a valid Student ID.");
    }

    Student* existing = manager.findStudent(id);

    // Same message for an unknown ID and a wrong password
    if (existing == nullptr) {
        throw RegistrationException(ErrorType::AuthenticationFailed, "Invalid Student ID or password.");
    }

    if (existing->getPasswordHash().empty()) {
        // Account created before passwords existed: set the first password now
        cout << "This account needs a password for future logins.\n";
        string hash;
        if (!choosePassword(hash)) return false;
        manager.setStudentPassword(id, hash);
    } else {
        string password;
        if (!readPassword("Enter your password: ", password)) return false;
        if (!matchesPassword(password, existing->getPasswordHash())) {
            throw RegistrationException(ErrorType::AuthenticationFailed, "Invalid Student ID or password.");
        }
    }

    *this = *existing;

    cout << "\nWelcome, student " << getStudentID() << "!" << endl;
    return true;
}

// ------------------------------------
// CREATE ACCOUNT
// ------------------------------------

bool Student::createAccount(RegistrationManager& manager) {

    string name;
    string email;
    string hash;

    cout << "\n---- CREATE STUDENT ACCOUNT ----" << endl;

    if (!askValid("Full name: ", validName,
                  "Invalid name! It must contain letters and no '|'.", name)) return false;
    if (!askValid("Email (e.g. name@example.com): ", validEmail,
                  "Invalid email! Use the form name@example.com.", email)) return false;
    if (!choosePassword(hash)) return false;

    *this = Student(manager.nextStudentID(), name, email, hash);
    manager.addStudent(*this);   // throws if the student cannot be added

    cout << "Your new Student ID is " << getStudentID()
         << ". Use it with your password to log in.\n";
    cout << "\nWelcome, student " << getStudentID() << "!" << endl;
    return true;
}

// ------------------------------------
// MENU
// ------------------------------------

void Student::menu(RegistrationManager& manager) {

    int choice;

    while (true) {

        cout << "\n===== STUDENT MENU (" << getStudentID() << ") =====" << endl;
        cout << "1. View Available Courses" << endl;
        cout << "2. Register for a Course" << endl;
        cout << "3. Drop a Course" << endl;
        cout << "4. View My Schedule" << endl;
        cout << "5. Check Schedule Conflicts" << endl;
        cout << "0. Logout" << endl;

        if (!readInt("Enter your choice: ", choice)) return;

        switch (choice) {

            case 1: viewAvailableCourses(manager); break;
            case 2: registerForCourse(manager); break;
            case 3: dropCourse(manager); break;
            case 4: viewSchedule(manager); break;
            case 5: checkScheduleConflicts(manager); break;

            case 0:
                cout << "Student logged out successfully!" << endl;
                return;

            default:
                cout << "Invalid choice! Please try again." << endl;
        }
    }
}

// ------------------------------------
// ACTIONS
// ------------------------------------

void Student::viewAvailableCourses(RegistrationManager& manager) {
    manager.displayCourses();
}

void Student::registerForCourse(RegistrationManager& manager) {
    string courseID;
    if (!readLine("Enter Course ID to register: ", courseID)) return;
    try {
        manager.registerCourse(getStudentID(), courseID);
    } catch (const RegistrationException& e) {
        cout << "Error: " << e.what() << endl;
    }
}

void Student::dropCourse(RegistrationManager& manager) {
    string courseID;
    if (!readLine("Enter Course ID to drop: ", courseID)) return;
    try {
        manager.dropCourse(getStudentID(), courseID);
    } catch (const RegistrationException& e) {
        cout << "Error: " << e.what() << endl;
    }
}

// Earlier day first, then earlier start time
static bool comesBefore(const Course* a, const Course* b) {
    if (a->getDayOrder() != b->getDayOrder()) {
        return a->getDayOrder() < b->getDayOrder();
    }
    return a->getStartMinutes() < b->getStartMinutes();
}

void Student::viewSchedule(RegistrationManager& manager) {

    vector<Course*> mine = manager.getStudentCourses(getStudentID());

    if (mine.empty()) {
        cout << "\nNo registered courses found.\n";
        return;
    }

    sort(mine.begin(), mine.end(), comesBefore);

    cout << "\n========================================\n";
    cout << "       STUDENT WEEKLY SCHEDULE\n";
    cout << "========================================\n";
    cout << "Student ID: " << getStudentID() << "\n";

    string currentDay = "";

    for (size_t i = 0; i < mine.size(); i++) {

        if (mine[i]->getDay() != currentDay) {
            currentDay = mine[i]->getDay();
            cout << "\n--- " << currentDay << " ---\n";
        }

        cout << mine[i]->getCourseName()
             << " (" << mine[i]->getCourseID() << ", " << mine[i]->getCourseType() << ")"
             << "\nTime: " << mine[i]->getStartTime()
             << " - " << mine[i]->getEndTime()
             << "\n\n";
    }

    cout << "========================================\n";
}

void Student::checkScheduleConflicts(RegistrationManager& manager) {

    vector<Course*> mine = manager.getStudentCourses(getStudentID());

    if (mine.size() < 2) {
        cout << "\nNo schedule conflicts found.\n";
        return;
    }

    bool conflictFound = false;

    cout << "\n========================================\n";
    cout << "       SCHEDULE CONFLICT CHECK\n";
    cout << "========================================\n";

    for (size_t i = 0; i < mine.size(); i++) {
        for (size_t j = i + 1; j < mine.size(); j++) {

            if (!mine[i]->conflictsWith(*mine[j])) continue;

            conflictFound = true;

            int overlapStart = max(mine[i]->getStartMinutes(), mine[j]->getStartMinutes());
            int overlapEnd = min(mine[i]->getEndMinutes(), mine[j]->getEndMinutes());

            cout << "\nCONFLICT DETECTED!\n";
            cout << "Day: " << mine[i]->getDay() << endl;
            cout << "Course 1: " << mine[i]->getCourseName()
                 << " (" << mine[i]->getCourseID() << ")" << endl;
            cout << "Course 2: " << mine[j]->getCourseName()
                 << " (" << mine[j]->getCourseID() << ")" << endl;
            cout << "Overlapping time: " << Course::formatTime(overlapStart)
                 << " - " << Course::formatTime(overlapEnd) << endl;
        }
    }

    if (!conflictFound) {
        cout << "\nNo schedule conflicts found!"
             << "\nAll courses have different time slots.\n";
    }

    cout << "========================================\n";
}
