#include <iostream>
#include <memory>

#include "include/User.h"
#include "include/Student.h"
#include "include/Admin.h"
#include "include/RegistrationManager.h"
#include "include/RegistrationException.h"
#include "include/Input.h"

using namespace std;

int main() {

    RegistrationManager manager;

    // Load saved students, courses and registrations once at start-up
    manager.loadFromFile();

    int choice;

    while (true) {

        cout << "\n===== UNIVERSITY COURSE REGISTRATION SYSTEM =====" << endl;
        cout << "1. Student Login" << endl;
        cout << "2. Create Student Account" << endl;
        cout << "3. Admin Login" << endl;
        cout << "0. Exit" << endl;

        if (!readInt("Enter your choice: ", choice)) break;

        if (choice == 0) {
            cout << "\nThank you for using the system!" << endl;
            break;
        }

        if (choice < 1 || choice > 3) {
            cout << "Invalid choice! Please select 0, 1, 2, or 3." << endl;
            continue;
        }

        // One User pointer can hold a Student or an Admin (polymorphism).
        // unique_ptr deletes it even if an exception is thrown.
        unique_ptr<User> user;

        try {
            bool ok = false;

            if (choice == 1) {
                user.reset(new Student());
                ok = user->login(manager);
            }
            else if (choice == 2) {
                Student* student = new Student();
                user.reset(student);
                ok = student->createAccount(manager);
            }
            else {
                user.reset(new Admin());
                ok = user->login(manager);
            }

            if (ok) {
                user->menu(manager);
            }
        }
        catch (const RegistrationException& e) {
            cout << "\nError (" << e.getTypeName() << "): " << e.what() << endl;
        }
        catch (const exception& e) {
            cout << "\nUnexpected error: " << e.what() << endl;
        }
    }

    return 0;
}
