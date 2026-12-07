#include "atm.hh"
#include "setboard.hh"

Atm::Atm() :
    cash_(ATM_CASH_AT_BEGINNING)
{

}

Atm::~Atm()
{

}

Interface::Location Atm::getLocation() const{
    return location_;
}

QString Atm::getName() const
{
    return name_;
}

void Atm::setLocation(const Interface::Location &location)
{
    location_ = location;
}

void Atm::setName(const QString &name)
{
    name_ = name;
}
