#include "model.hpp"

// User实现
User::User(int id, std::string name, std::string pwd, std::string state) :
    _id(id),
    _name(std::move(name)),
    _password(std::move(pwd)),
    _state(std::move(state)) 
{}

// Group实现
Group::Group(int id, std::string name, std::string desc) :
    _id(id),
    _name(std::move(name)),
    _desc(std::move(desc)) 
{}