#include "../include/Student.h"
#include "../include/RegistrationManager.h"
#include "../include/Input.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cctype>
#include <iostream>
#include <vector>

namespace {

bool readPassword(const string& prompt, string& password) {
    cout << prompt << flush;
#ifdef _WIN32
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    bool hidden = GetConsoleMode(input, &mode) &&
                  SetConsoleMode(input, mode & ~ENABLE_ECHO_INPUT);
#else
    termios mode;
    bool hidden = false;
    if (tcgetattr(STDIN_FILENO, &mode) == 0) {
        termios noEcho = mode;
        noEcho.c_lflag &= ~ECHO;
        hidden = tcsetattr(STDIN_FILENO, TCSANOW, &noEcho) == 0;
    }
#endif
    bool read = readLine("", password);
    if (hidden) {
#ifdef _WIN32
        SetConsoleMode(input, mode);
#else
        tcsetattr(STDIN_FILENO, TCSANOW, &mode);
#endif
        cout << '\n';
    }
    return read;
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

bool choosePassword(string& hash) {
    string password, confirmation;
    if (!readPassword("Create password: ", password)) return false;
    bool upper = false, lower = false, digit = false;
    for (unsigned char ch : password) {
        upper |= std::isupper(ch) != 0;
        lower |= std::islower(ch) != 0;
        digit |= std::isdigit(ch) != 0;
    }
    if (password.size() < 8 || !upper || !lower || !digit) {
        cout << "Use at least 8 characters with an uppercase letter, a lowercase letter, and a number.\n";
        return false;
    }
    if (!readPassword("Confirm password: ", confirmation)) return false;
    if (password != confirmation) {
        cout << "Passwords do not match.\n";
        return false;
    }
    hash = deriveHash(password, "");
    if (hash.empty()) cout << "Could not create the password.\n";
    return !hash.empty();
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

string Student::getRole() const {
    return "Student";
}

// ------------------------------------
// LOGIN
// ------------------------------------

bool Student::login(RegistrationManager& manager) {

    string id;

    cout << "\n---- STUDENT LOGIN ----" << endl;

    if (!readLine("Enter your Student ID (or press Enter to create an account): ", id)) return false;

    if (!safeText(id)) {
        cout << "Invalid Student ID!" << endl;
        return false;
    }

    Student* existing = manager.findStudent(id);

    if (existing != nullptr) {
        if (existing->getPasswordHash().empty()) {
            cout << "This account needs a password for future logins.\n";
            string hash;
            if (!choosePassword(hash) || !manager.setStudentPassword(id, hash)) return false;
        } else {
            string password;
            if (!readPassword("Enter your password: ", password)) return false;
            if (!matchesPassword(password, existing->getPasswordHash())) {
                cout << "Incorrect password.\n";
                return false;
            }
        }
        *this = *existing;
    }
    else {

        string answer;
        string name;
        string email;

        if (!id.empty()) {
            cout << "No student with this ID was found." << endl;
            if (!readLine("Create a new account? (y/n): ", answer)) return false;
            if (answer != "y" && answer != "Y") return false;
        }

        if (!readLine("Full name: ", name)) return false;
        if (!readLine("Email: ", email)) return false;

        string hash;
        if (!choosePassword(hash)) return false;
        *this = Student(manager.nextStudentID(), name, email, hash);

        if (!manager.addStudent(*this)) return false;
        cout << "Your new Student ID is " << getUserID() << ". Use it to log in.\n";
    }

    cout << "\nWelcome, student " << getUserID() << "!" << endl;
    return true;
}

// ------------------------------------
// MENU
// ------------------------------------

void Student::menu(RegistrationManager& manager) {

    int choice;

    while (true) {

        cout << "\n===== STUDENT MENU (" << getUserID() << ") =====" << endl;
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
    manager.registerCourse(getUserID(), courseID);
}

void Student::dropCourse(RegistrationManager& manager) {
    string courseID;
    if (!readLine("Enter Course ID to drop: ", courseID)) return;
    manager.dropCourse(getUserID(), courseID);
}

// Earlier day first, then earlier start time
static bool comesBefore(const Course* a, const Course* b) {
    if (a->getDayOrder() != b->getDayOrder()) {
        return a->getDayOrder() < b->getDayOrder();
    }
    return a->getStartMinutes() < b->getStartMinutes();
}

void Student::viewSchedule(RegistrationManager& manager) {

    vector<Course*> mine = manager.getStudentCourses(getUserID());

    if (mine.empty()) {
        cout << "\nNo registered courses found.\n";
        return;
    }

    sort(mine.begin(), mine.end(), comesBefore);

    cout << "\n========================================\n";
    cout << "       STUDENT WEEKLY SCHEDULE\n";
    cout << "========================================\n";
    cout << "Student ID: " << getUserID() << "\n";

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

    vector<Course*> mine = manager.getStudentCourses(getUserID());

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
