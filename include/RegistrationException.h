#ifndef REGISTRATIONEXCEPTION_H
#define REGISTRATIONEXCEPTION_H

#include <exception>
#include <string>

// The kind of problem that happened
enum class ErrorType {
    InvalidInput,           // bad or missing data (empty ID, wrong time format, ...)
    NotFound,               // student, course or registration does not exist
    Duplicate,              // already exists (course ID, registration, email, ...)
    CapacityFull,           // no seats left, or a list reached its maximum size
    AuthenticationFailed,   // wrong ID / username / password
    FileError               // a data file could not be written
};

// Custom exception used by the whole program. It inherits from std::exception,
// so it can also be caught as a normal std::exception.
class RegistrationException : public std::exception {

private:
    ErrorType type;
    std::string message;

public:
    RegistrationException(ErrorType errorType, const std::string& text);
    virtual ~RegistrationException() noexcept {}

    const char* what() const noexcept override;   // the message
    ErrorType getType() const;
    std::string getTypeName() const;              // e.g. "Not found"
};

#endif
