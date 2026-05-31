#pragma once

#include <stdexcept>

namespace lab7 {

// иерархия ошибок нужна для того, чтобы по типу исключения понимать,
// на каком слое произошла проблема: ввод, сеть, JSON или поиск данных.
class AppError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class HttpError : public AppError {
public:
    using AppError::AppError;
};

class ParseError : public AppError {
public:
    using AppError::AppError;
};

class NotFoundError : public AppError {
public:
    using AppError::AppError;
};

class ValidationError : public AppError {
public:
    using AppError::AppError;
};

}  // namespace lab7
