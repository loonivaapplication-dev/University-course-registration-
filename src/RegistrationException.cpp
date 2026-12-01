#include "../include/RegistrationException.h"

RegistrationException::RegistrationException(ErrorType errorType, const std::string& text)
    : type(errorType), message(text) {
}

const char* RegistrationException::what() const noexcept {
    return message.c_str();
}

ErrorType RegistrationException::getType() const {
    return type;
}

std::string RegistrationException::getTypeName() const {
    switch (type) {
        case ErrorType::InvalidInput:         return "Invalid input";
        case ErrorType::NotFound:             return "Not found";
        case ErrorType::Duplicate:            return "Duplicate";
        case ErrorType::CapacityFull:         return "Capacity full";
        case ErrorType::AuthenticationFailed: return "Authentication failed";
        case ErrorType::FileError:            return "File error";
    }
    return "Error";
}
