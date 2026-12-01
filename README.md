# University-course-registration-
This is a project assignment given by professor kaleb for our OOP-II class
### GitHub Instructions for Everyone

1. Before coding, switch your branch from `main` to your assigned branch (your name).
2. Create your files and paste/write your code in the appropriate files.
3. Once you're done, click **Commit Changes** and push your changes to your own branch.
4. If GitHub shows that your branch is "4 commits behind main", don't worry. We'll merge everyone's branches into `main` once everyone has finished coding.
5. You can also create a Pull Request if you've created new files, as long as your changes don't overlap with another member's files or cause conflicts.
6. **DO NOT DELETE YOUR BRANCH.** Keep it until the entire project is completed.

**Remember:** Work only on your assigned branch. Don't directly edit or push to `main`.

---

## Project Structure

```
UniversityRegistration/
├── main.cpp          program entry point (main menu)
├── include/          all header files (.h), including Input.h (input helpers)
├── src/              all source files (.cpp)
└── data/             students.txt, courses.txt, registrations.txt
```

## Classes

```
User (abstract)                 Course (abstract)
 ├── Student                     ├── LectureCourse
 └── Admin                       ├── LabCourse
                                 └── SeminarCourse

Registration                    RegistrationManager
(student + course record)       (owns all courses, students and registrations,
                                 and saves / loads the files)

RegistrationException : std::exception
(custom exception: ErrorType + message, thrown for invalid input, not found,
 duplicates, full lists, failed logins and file errors)
```

## OOP concepts used

| Concept | Where |
|---|---|
| **Inheritance** | `Student` and `Admin` inherit from `User`; `LectureCourse`, `LabCourse` and `SeminarCourse` inherit from `Course` |
| **Exception handling** | `RegistrationException` (`include/RegistrationException.h`) is thrown by `RegistrationManager`, `Student::login()` and `Admin::login()`, and caught in the student/admin menus and in `main.cpp` |
| **Polymorphism** | The `User` pointer in `main.cpp` can be a `Student` or an `Admin` and calls the right `login()` / `menu()`. `Course::showDetails()` calls the virtual `showFeatures()` / `getCourseType()` of each course type |
| **Abstraction** | `User` and `Course` are abstract (pure virtual functions), so they cannot be created directly |
| **Encapsulation** | All data members are `private`; they are read through getters and changed through setters or checked functions such as `Course::update()` |
| **Composition** | `RegistrationManager` contains the students, courses and registrations |

## data/courses.txt format
`ID|Name|Credits|Instructor|Capacity|Enrolled|Day|Start|End|Type`  (Type = Lecture, Lab or Seminar; lines without a Type are loaded as Lecture)

## Build and run

Install a C++ compiler and the OpenSSL development libraries. Compile from the
repository root and run from the same folder so the program can find `data/`.
The integrated program uses `main.cpp` and `src/`.

Install OpenSSL first if the compiler reports `openssl/crypto.h: No such file`:

- Ubuntu/Debian: `sudo apt install build-essential libssl-dev`
- macOS (Homebrew): `brew install openssl`, then add
  `-I$(brew --prefix openssl)/include -L$(brew --prefix openssl)/lib` to the command below
- Windows (MSYS2 UCRT64): `pacman -S mingw-w64-ucrt-x86_64-openssl`

On Linux or macOS (with OpenSSL headers and libraries on the compiler search path):

```sh
g++ -std=c++11 main.cpp src/*.cpp -o UniversityRegistration -lcrypto
./UniversityRegistration
```

On Windows with the MSYS2 UCRT64 compiler and OpenSSL installed:

```powershell
g++ -std=c++11 main.cpp src/Admin.cpp src/Course.cpp src/LabCourse.cpp src/LectureCourse.cpp src/Registration.cpp src/RegistrationException.cpp src/RegistrationManager.cpp src/SeminarCourse.cpp src/Student.cpp src/User.cpp -o UniversityRegistration.exe -lcrypto
.\UniversityRegistration.exe
```

## Student login

The main menu has three entries: **1. Student Login**, **2. Create Student Account**
and **3. Admin Login**.

**Login:** the student enters their **Student ID** and **password** (`Student::login()`).
A wrong ID or password throws a `RegistrationException` (the same message is shown
for both, so the program does not reveal which IDs exist).

**Create account:** the student enters a name (must contain letters), an email
(`name@example.com`, must not already be registered) and a password. The program assigns a
numeric ID (the first new student gets 1, then 2, 3, ...; an ID that is already used
by a saved student is skipped) and displays it. Use that ID and the password to log in next time. `Student::getStudentID()` returns
the ID.

Accounts created before passwords were introduced set and confirm their password the
first time they log in with their ID. For those existing accounts, whoever has access to
the program and knows the student ID can set the first password. Complete first-time
setup in a trusted environment.

Passwords need at least eight characters, an uppercase letter, a lowercase letter, and a
digit. If a password is rejected or the confirmation does not match, you are asked again
(press Enter to cancel). The student file stores a salted password hash.

## Error handling

All failures use `RegistrationException`, which carries an `ErrorType`
(`InvalidInput`, `NotFound`, `Duplicate`, `CapacityFull`, `AuthenticationFailed`,
`FileError`) and a message (`what()`). If saving to a file fails, the change made in
memory is undone before the exception is passed on.
