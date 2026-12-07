#include "bar.hh"

Bar::Bar()
{

}

Bar::~Bar()
{

}

Interface::Location Bar::getLocation() const{
    return location_;
}

QString Bar::getName() const
{
    return name_;
}

void Bar::setLocation(const Interface::Location &location)
{
    location_ = location;
}

void Bar::setName(const QString &name)
{
    name_ = name;
}


