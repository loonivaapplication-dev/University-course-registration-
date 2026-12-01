#include "../include/RegistrationManager.h"
#include "../include/LectureCourse.h"
#include "../include/LabCourse.h"
#include "../include/SeminarCourse.h"
#include "../include/Input.h"
#include "../include/RegistrationException.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdio>
#include <fstream>
#include <iostream>

// Folder that holds students.txt, courses.txt and registrations.txt
#define DATA_DIR "data/"

RegistrationManager::RegistrationManager() {
}

RegistrationManager::~RegistrationManager() {
    clearAll();
}

void RegistrationManager::clearAll() {
    for (size_t i = 0; i < courses.size(); i++) {
        delete courses[i];
    }
    courses.clear();
    students.clear();
    registrations.clear();
}

// ------------------------------------
// PRIVATE HELPERS
// ------------------------------------

int RegistrationManager::findCourseIndex(const string& id) const {
    for (size_t i = 0; i < courses.size(); i++) {
        if (courses[i]->getCourseID() == id) return (int)i;
    }
    return -1;
}

int RegistrationManager::findStudentIndex(const string& id) const {
    for (size_t i = 0; i < students.size(); i++) {
        if (students[i].getStudentID() == id) return (int)i;
    }
    return -1;
}

// Registration IDs look like R1, R2, ... The new ID is one higher than the
// largest number in use, so an ID is not handed out again after a drop.
string RegistrationManager::newRegistrationID() const {
    int highest = 0;
    for (size_t i = 0; i < registrations.size(); i++) {
        const string id = registrations[i].getRegistrationID();
        int number = 0;
        if (id.size() > 1 && id[0] == 'R' && parseNumber(id.substr(1), number) && number > highest) {
            highest = number;
        }
    }
    string id = "R" + to_string(highest + 1);
    // Fallback for hand-edited files with unusual IDs
    int n = highest + 1;
    while (true) {
        bool used = false;
        for (size_t i = 0; i < registrations.size(); i++) {
            if (registrations[i].getRegistrationID() == id) used = true;
        }
        if (!used) return id;
        id = "R" + to_string(++n);
    }
}

// True if two of this student's courses overlap
bool RegistrationManager::hasConflict(const string& studentID) const {
    vector<Course*> mine = getStudentCourses(studentID);
    for (size_t i = 0; i < mine.size(); i++) {
        for (size_t j = i + 1; j < mine.size(); j++) {
            if (mine[i]->conflictsWith(*mine[j])) return true;
        }
    }
    return false;
}

// ------------------------------------
// SAVE
// ------------------------------------

bool RegistrationManager::saveStudents() const {
    const char* temporary = DATA_DIR "students.txt.tmp";
    ofstream file(temporary);
    if (!file.is_open()) {
        throw RegistrationException(ErrorType::FileError, "Cannot open students.txt for writing.");
    }
    for (size_t i = 0; i < students.size(); i++) {
        file << students[i].getStudentID() << "|"
             << students[i].getName() << "|"
             << students[i].getEmail() << "|" << students[i].getPasswordHash() << "\n";
    }
    file.close();
    if (!file.fail()) {
#ifdef _WIN32
        if (MoveFileExA(temporary, DATA_DIR "students.txt",
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
#else
        if (std::rename(temporary, DATA_DIR "students.txt") == 0) return true;
#endif
    }
    std::remove(temporary);
    throw RegistrationException(ErrorType::FileError, "Writing students.txt failed.");
}

bool RegistrationManager::saveCourses() const {
    ofstream file(DATA_DIR "courses.txt");
    if (!file.is_open()) {
        throw RegistrationException(ErrorType::FileError, "Cannot open courses.txt for writing.");
    }
    for (size_t i = 0; i < courses.size(); i++) {
        const Course* c = courses[i];
        file << c->getCourseID() << "|"
             << c->getCourseName() << "|"
             << c->getCredits() << "|"
             << c->getInstructor() << "|"
             << c->getCapacity() << "|"
             << c->getEnrolledStudents() << "|"
             << c->getDay() << "|"
             << c->getStartTime() << "|"
             << c->getEndTime() << "|"
             << c->getCourseType() << "\n";
    }
    file.close();
    if (file.fail()) {
        throw RegistrationException(ErrorType::FileError, "Writing courses.txt failed.");
    }
    return true;
}

bool RegistrationManager::saveRegistrations() const {
    ofstream file(DATA_DIR "registrations.txt");
    if (!file.is_open()) {
        throw RegistrationException(ErrorType::FileError, "Cannot open registrations.txt for writing.");
    }
    for (size_t i = 0; i < registrations.size(); i++) {
        file << registrations[i].getRegistrationID() << "|"
             << registrations[i].getStudentID() << "|"
             << registrations[i].getCourseID() << "\n";
    }
    file.close();
    if (file.fail()) {
        throw RegistrationException(ErrorType::FileError, "Writing registrations.txt failed.");
    }
    return true;
}

// All three are attempted, even if one of them fails.
// Throws a FileError that lists every file that failed.
bool RegistrationManager::saveToFile() const {
    string problems = "";
    try { saveStudents(); }
    catch (const RegistrationException& e) { problems += string(e.what()) + " "; }
    try { saveCourses(); }
    catch (const RegistrationException& e) { problems += string(e.what()) + " "; }
    try { saveRegistrations(); }
    catch (const RegistrationException& e) { problems += string(e.what()) + " "; }

    if (!problems.empty()) {
        throw RegistrationException(ErrorType::FileError, "Some data could not be saved. " + problems);
    }
    return true;
}

// ------------------------------------
// LOAD
// ------------------------------------

bool RegistrationManager::loadStudents() {

    ifstream file(DATA_DIR "students.txt");
    if (!file.is_open()) {
        cout << "Warning: students.txt not found.\n";
        return false;
    }

    string line;
    bool valid = true;
    int lineNumber = 0;

    while (getline(file, line)) {
        lineNumber++;
        if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        if (line.empty()) continue;

        vector<string> f = splitFields(line);

        if ((f.size() != 3 && f.size() != 4) || f[0].empty() || findStudentIndex(f[0]) != -1) {
            cout << "Invalid student record skipped (line " << lineNumber << ").\n";
            valid = false;
            continue;
        }
        if ((int)students.size() >= MAX_STUDENTS) {
            cout << "Warning: too many students, the rest were ignored.\n";
            valid = false;
            break;
        }
        students.push_back(Student(f[0], f[1], f[2], f.size() == 4 ? f[3] : ""));
    }

    cout << "Students loaded: " << students.size() << endl;
    return valid;
}

bool RegistrationManager::loadCourses() {

    ifstream file(DATA_DIR "courses.txt");
    if (!file.is_open()) {
        cout << "Warning: courses.txt not found.\n";
        return false;
    }

    string line;
    bool valid = true;
    int lineNumber = 0;

    while (getline(file, line)) {
        lineNumber++;
        if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        if (line.empty()) continue;

        vector<string> f = splitFields(line);

        // 9 fields = old format without a type (treated as a Lecture), 10 = with type
        int credits = 0, capacity = 0, enrolled = 0;
        Course* course = nullptr;

        if ((f.size() == 9 || f.size() == 10) &&
            parseNumber(f[2], credits) && parseNumber(f[4], capacity) &&
            parseNumber(f[5], enrolled)) {

            string type = (f.size() == 10) ? f[9] : "Lecture";
            course = createCourse(type, f[0], f[1], credits, f[3], capacity,
                                  enrolled, f[6], f[7], f[8]);
        }

        if (course == nullptr || !course->isValid() || findCourseIndex(f[0]) != -1) {
            cout << "Invalid course record skipped (line " << lineNumber << ").\n";
            delete course;
            valid = false;
            continue;
        }
        if ((int)courses.size() >= MAX_COURSES) {
            cout << "Warning: too many courses, the rest were ignored.\n";
            delete course;
            valid = false;
            break;
        }
        courses.push_back(course);
    }

    cout << "Courses loaded: " << courses.size() << endl;
    return valid;
}

bool RegistrationManager::loadRegistrations() {

    ifstream file(DATA_DIR "registrations.txt");
    if (!file.is_open()) {
        cout << "Warning: registrations.txt not found.\n";
        return false;
    }

    string line;
    bool valid = true;
    int lineNumber = 0;

    while (getline(file, line)) {
        lineNumber++;
        if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        if (line.empty()) continue;

        vector<string> f = splitFields(line);

        if (f.size() != 3 || f[0].empty() || f[1].empty() || f[2].empty()) {
            cout << "Invalid registration record skipped (line " << lineNumber << ").\n";
            valid = false;
            continue;
        }
        if (!studentExists(f[1]) || !courseExists(f[2])) {
            cout << "Registration skipped (unknown student or course, line " << lineNumber << ").\n";
            valid = false;
            continue;
        }
        bool duplicate = false;
        for (size_t i = 0; i < registrations.size(); i++) {
            if (registrations[i].getRegistrationID() == f[0] ||
                (registrations[i].getStudentID() == f[1] && registrations[i].getCourseID() == f[2])) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            cout << "Duplicate registration skipped (line " << lineNumber << ").\n";
            valid = false;
            continue;
        }
        if ((int)registrations.size() >= MAX_REGISTRATIONS) {
            cout << "Warning: too many registrations, the rest were ignored.\n";
            valid = false;
            break;
        }
        registrations.push_back(Registration(f[0], f[1], f[2]));
    }

    cout << "Registrations loaded: " << registrations.size() << endl;
    return valid;
}

bool RegistrationManager::loadFromFile() {

    cout << "\nLoading saved data...\n";
    clearAll();

    bool a = loadStudents();
    bool b = loadCourses();
    bool c = loadRegistrations();

    if (!(a && b && c)) {
        cout << "Some data could not be loaded.\n";
        return false;
    }
    return true;
}

// ------------------------------------
// STUDENTS
// ------------------------------------

bool RegistrationManager::studentExists(const string& id) const {
    return findStudentIndex(id) != -1;
}

Student* RegistrationManager::findStudent(const string& id) {
    int index = findStudentIndex(id);
    if (index == -1) return nullptr;
    return &students[index];
}

bool RegistrationManager::setStudentPassword(const string& id, const string& hash) {
    Student* student = findStudent(id);
    if (student == nullptr) {
        throw RegistrationException(ErrorType::NotFound, "Student not found!");
    }
    if (hash.empty()) {
        throw RegistrationException(ErrorType::InvalidInput, "The password could not be created.");
    }
    if (!student->getPasswordHash().empty()) {
        throw RegistrationException(ErrorType::InvalidInput, "This account already has a password.");
    }
    Student previous = *student;
    *student = Student(id, previous.getName(), previous.getEmail(), hash);
    try {
        saveStudents();
    } catch (...) {
        *student = previous;   // undo the change if the file could not be written
        throw;
    }
    return true;
}

// New students get the smallest unused whole number: 1, 2, 3, ...
// (a number that is already taken, such as an old saved ID, is skipped)
string RegistrationManager::nextStudentID() const {
    for (int candidate = 1; ; candidate++) {
        bool taken = false;
        for (size_t i = 0; i < students.size(); i++) {
            int existing = 0;
            if (parseNumber(students[i].getStudentID(), existing) && existing == candidate) {
                taken = true;
                break;
            }
        }
        if (!taken) return to_string(candidate);
    }
}

bool RegistrationManager::addStudent(const Student& student) {
    if (student.getStudentID().empty() || !safeText(student.getStudentID()) ||
        !safeText(student.getName()) || !safeText(student.getEmail())) {
        throw RegistrationException(ErrorType::InvalidInput,
                                    "Invalid student information (empty ID or '|' not allowed).");
    }
    if (studentExists(student.getStudentID())) {
        throw RegistrationException(ErrorType::Duplicate, "Student already exists!");
    }
    for (size_t i = 0; i < students.size(); i++) {
        if (!student.getEmail().empty() && students[i].getEmail() == student.getEmail()) {
            throw RegistrationException(ErrorType::Duplicate, "Email already registered!");
        }
    }
    if ((int)students.size() >= MAX_STUDENTS) {
        throw RegistrationException(ErrorType::CapacityFull, "Student list is full!");
    }

    students.push_back(student);
    try {
        saveStudents();
    } catch (...) {
        students.pop_back();
        throw;
    }
    cout << "Student added successfully!\n";
    return true;
}

// ------------------------------------
// COURSES
// ------------------------------------

// Creates the right kind of course for the given type, or nullptr if the type is unknown
Course* RegistrationManager::createCourse(const string& type, const string& id,
                                          const string& name, int credits,
                                          const string& instructor, int capacity,
                                          int enrolled, const string& day,
                                          const string& start, const string& end) const {
    string t = type;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] >= 'A' && t[i] <= 'Z') t[i] = t[i] + ('a' - 'A');
    }

    if (t == "lecture") {
        return new LectureCourse(id, name, credits, instructor, capacity, enrolled, day, start, end);
    }
    if (t == "lab") {
        return new LabCourse(id, name, credits, instructor, capacity, enrolled, day, start, end);
    }
    if (t == "seminar") {
        return new SeminarCourse(id, name, credits, instructor, capacity, enrolled, day, start, end);
    }
    return nullptr;
}

bool RegistrationManager::courseExists(const string& id) const {
    return findCourseIndex(id) != -1;
}

Course* RegistrationManager::findCourse(const string& id) const {
    int index = findCourseIndex(id);
    if (index == -1) return nullptr;
    return courses[index];
}

bool RegistrationManager::addCourse(Course* course) {
    if (course == nullptr || !course->isValid()) {
        delete course;
        throw RegistrationException(ErrorType::InvalidInput,
                                    "Invalid course information (check ID, credits, capacity, day and times)!");
    }
    if (courseExists(course->getCourseID())) {
        delete course;
        throw RegistrationException(ErrorType::Duplicate, "Course already exists!");
    }
    if ((int)courses.size() >= MAX_COURSES) {
        delete course;
        throw RegistrationException(ErrorType::CapacityFull, "Course list is full!");
    }

    courses.push_back(course);
    try {
        saveToFile();
    } catch (...) {
        courses.pop_back();
        delete course;
        throw;
    }
    cout << "Course added successfully!\n";
    return true;
}

bool RegistrationManager::editCourse(const string& id, const string& name, int credits,
                                     const string& instructor, int capacity,
                                     const string& day, const string& start,
                                     const string& end) {
    Course* course = findCourse(id);
    if (course == nullptr) {
        throw RegistrationException(ErrorType::NotFound, "Course not found!");
    }

    // Remember the old values so the edit can be undone if saving fails
    const string oldName = course->getCourseName();
    const int oldCredits = course->getCredits();
    const string oldInstructor = course->getInstructor();
    const int oldCapacity = course->getCapacity();
    const string oldDay = course->getDay();
    const string oldStart = course->getStartTime();
    const string oldEnd = course->getEndTime();

    if (!course->update(name, credits, instructor, capacity, day, start, end)) {
        throw RegistrationException(ErrorType::InvalidInput,
                                    "Invalid course information (check capacity, day and times)!");
    }

    try {
        saveToFile();
    } catch (...) {
        course->update(oldName, oldCredits, oldInstructor, oldCapacity, oldDay, oldStart, oldEnd);
        throw;
    }
    cout << "Course updated successfully!\n";
    return true;
}

bool RegistrationManager::deleteCourse(const string& id) {
    int index = findCourseIndex(id);
    if (index == -1) {
        throw RegistrationException(ErrorType::NotFound, "Course not found!");
    }

    delete courses[index];
    courses.erase(courses.begin() + index);

    // Remove registrations of the deleted course so none point to a missing course
    for (size_t i = registrations.size(); i > 0; i--) {
        if (registrations[i - 1].getCourseID() == id) {
            registrations.erase(registrations.begin() + (i - 1));
        }
    }

    saveToFile();
    cout << "Course deleted successfully!\n";
    return true;
}

// ------------------------------------
// REGISTER / DROP
// ------------------------------------

bool RegistrationManager::registerCourse(const string& studentID, const string& courseID) {
    if (!studentExists(studentID)) {
        throw RegistrationException(ErrorType::NotFound, "Student does not exist!");
    }

    Course* course = findCourse(courseID);
    if (course == nullptr) {
        throw RegistrationException(ErrorType::NotFound, "Course does not exist!");
    }

    for (size_t i = 0; i < registrations.size(); i++) {
        if (registrations[i].getStudentID() == studentID &&
            registrations[i].getCourseID() == courseID) {
            throw RegistrationException(ErrorType::Duplicate, "Duplicate registration!");
        }
    }

    if (course->isFull()) {
        throw RegistrationException(ErrorType::CapacityFull, "No seats available!");
    }
    if ((int)registrations.size() >= MAX_REGISTRATIONS) {
        throw RegistrationException(ErrorType::CapacityFull, "Registration list is full!");
    }

    registrations.push_back(Registration(newRegistrationID(), studentID, courseID));
    course->enrollOne();

    try {
        saveToFile();
    } catch (...) {
        registrations.pop_back();   // undo if the files could not be written
        course->dropOne();
        throw;
    }

    cout << "Registration successful!\n";
    if (hasConflict(studentID)) {
        cout << "Warning: this course overlaps with another of your courses.\n";
    }
    return true;
}

bool RegistrationManager::dropCourse(const string& studentID, const string& courseID) {
    for (size_t i = 0; i < registrations.size(); i++) {
        if (registrations[i].getStudentID() == studentID &&
            registrations[i].getCourseID() == courseID) {

            Registration removed = registrations[i];
            registrations.erase(registrations.begin() + i);

            Course* course = findCourse(courseID);
            bool seatFreed = (course != nullptr) && course->dropOne();

            try {
                saveToFile();
            } catch (...) {
                registrations.insert(registrations.begin() + i, removed);   // undo
                if (seatFreed) course->enrollOne();
                throw;
            }

            cout << "Course dropped successfully!\n";
            cout << "One seat is now available.\n";
            return true;
        }
    }

    throw RegistrationException(ErrorType::NotFound, "Registration not found!");
}

// All courses this student is registered in
vector<Course*> RegistrationManager::getStudentCourses(const string& studentID) const {
    vector<Course*> result;
    for (size_t i = 0; i < registrations.size(); i++) {
        if (registrations[i].getStudentID() != studentID) continue;

        Course* course = findCourse(registrations[i].getCourseID());
        if (course != nullptr) result.push_back(course);
    }
    return result;
}

// ------------------------------------
// DISPLAY
// ------------------------------------

void RegistrationManager::displayStudents() const {
    cout << "\n--- Students ---\n";
    if (students.empty()) {
        cout << "No students found.\n";
        return;
    }
    for (size_t i = 0; i < students.size(); i++) {
        students[i].displayInfo();
    }
}

void RegistrationManager::displayCourses() const {
    cout << "\n========== COURSE LIST ==========\n";
    if (courses.empty()) {
        cout << "No courses available.\n";
        return;
    }
    for (size_t i = 0; i < courses.size(); i++) {
        courses[i]->showDetails();   // each course type shows its own features
    }
}

void RegistrationManager::displayRegistrations() const {
    cout << "\n--- Course Registrations ---\n";
    if (registrations.empty()) {
        cout << "No registrations found.\n";
        return;
    }
    for (size_t i = 0; i < registrations.size(); i++) {
        registrations[i].showDetails();
    }
}
