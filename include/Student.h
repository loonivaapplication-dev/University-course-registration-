#ifndef STUDENT_H
#define STUDENT_H

#include "User.h"

// A Student is a kind of User (inheritance)
class Student : public User {

private:
    string passwordHash;

    // Actions available in the student menu
    void viewAvailableCourses(RegistrationManager& manager);
    void registerForCourse(RegistrationManager& manager);
    void dropCourse(RegistrationManager& manager);
    void viewSchedule(RegistrationManager& manager);
    void checkScheduleConflicts(RegistrationManager& manager);

public:
    Student();
    Student(const string& id, const string& name, const string& email, const string& hash = "");
    const string& getPasswordHash() const;
    string getStudentID() const;   // the student's ID (same value as getUserID())

    // Creates a new account (name, email, password) and gives it a new numeric ID
    bool createAccount(RegistrationManager& manager);

    // Student must enter their Student ID and password.
    // Returns true on success; throws RegistrationException if the ID or password is wrong.
    bool login(RegistrationManager& manager) override;
    void menu(RegistrationManager& manager) override;    // student menu
    string getRole() const override;
};

#endif
