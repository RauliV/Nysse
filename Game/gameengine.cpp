#include "gameengine.hh"
#include "setboard.hh"
#include <cmath>


GameEngine::GameEngine(std::shared_ptr<Player> playerInTurn,
                       std::shared_ptr<City> gameCity,
                       Interface::Location goalLocation):
    playerInT_(playerInTurn),
    gameCity_(gameCity),
    goalLocation_(goalLocation)
{
}

GameEngine::~GameEngine()
{
}

void GameEngine::addPlayerVec(std::vector<std::shared_ptr<Player> > playerVec)
{
    playerVec_ = playerVec;
}

std::list<std::shared_ptr<Interface::IActor>> GameEngine::getActors() const
{
    return gameCity_->getActors();
}

std::vector<std::shared_ptr<Interface::IStop>> GameEngine::getStops() const
{
    return gameCity_->getStops();
}

Interface::Location GameEngine::getGoalLocation() const
{
    return goalLocation_;
}

std::shared_ptr<Player> GameEngine::getPlayerInTurn() const
{
    return playerInT_;
}

std::vector<std::shared_ptr<Player>> GameEngine::getPlayers() const
{
    return playerVec_;
}

bool GameEngine::isGameOver() const
{
    return gameOver_;
}


// Laskee reitin linnuntietä paikasta A paikkaan B STEP_LENGTH-metrin askelin.
// Viimeistä pistettä (B) ei ole vektorissa; movePlayer siirtää lopuksi kohteeseen.
std::shared_ptr<std::vector<Interface::Location>> calculatePlayerRoute (Interface::Location A,
                                                                        Interface::Location B)
{
    std::vector<Interface::Location> returnVector;
    double distance = Interface::Location::calcDistance(A, B);
    int steps = static_cast<int>(distance / STEP_LENGTH);

    if (steps > 0)
    {
        double xStep = static_cast<double>(B.giveX() - A.giveX()) / steps;
        double yStep = static_cast<double>(B.giveY() - A.giveY()) / steps;

        for (int it = 1; it < steps; it++)
        {
            Interface::Location loci;
            loci.setXY(static_cast<int>(std::lround(A.giveX() + it * xStep)),
                       static_cast<int>(std::lround(A.giveY() + it * yStep)));
            returnVector.push_back(loci);
        }
    }
    return std::make_shared<std::vector<Interface::Location>> (returnVector);
}


// Matkan tikkimäärä: reitin askeleet jaettuna kulkuneuvon nopeudella
static int journeyTicks(std::size_t routeSteps, int speed)
{
    if (speed <= 0)
    {
        speed = 1;
    }
    return static_cast<int>((routeSteps + speed) / speed);
}

double GameEngine::calculateCost(std::shared_ptr<Interface::IVehicle> vehicle,
                                 Interface::Location targetLocation)
{
    auto route = calculatePlayerRoute(playerInT_->giveLocation(), targetLocation);
    if (auto scooter = std::dynamic_pointer_cast<Scooter>(vehicle))
    {
        return journeyTicks(route->size(), scooter->getSpeed()) * scooter->getCostPerTick();
    }
    if (auto taxi = std::dynamic_pointer_cast<Taxi>(vehicle))
    {
        return journeyTicks(route->size(), taxi->getSpeed()) * taxi->getCostPerTick();
    }
    return 0;
}

int GameEngine::calculateBatteryUsage(std::shared_ptr<Scooter> scooter,
                                      Interface::Location targetLocation)
{
    auto route = calculatePlayerRoute(playerInT_->giveLocation(), targetLocation);
    return static_cast<int>(std::ceil(journeyTicks(route->size(), scooter->getSpeed())
                                      * scooter->getBatteryPerTick()));
}


// Lähin tietyn tyyppinen paikka vuorossa olevan pelaajan läheltä
template <typename T>
std::shared_ptr<T> GameEngine::nearestOf(
        const std::vector<std::shared_ptr<Interface::IStop>>& places, double reach) const
{
    std::shared_ptr<T> nearest = nullptr;
    double best = reach;
    for (auto const& place : places)
    {
        auto typed = std::dynamic_pointer_cast<T>(place);
        if (typed == nullptr)
        {
            continue;
        }
        double d = Interface::Location::calcDistance(place->getLocation(),
                                                     playerInT_->giveLocation());
        if (d <= best)
        {
            best = d;
            nearest = typed;
        }
    }
    return nearest;
}

std::shared_ptr<Bar> GameEngine::nearestBar() const
{
    return playerInT_ ? nearestOf<Bar>(gameCity_->getStops(), STOP_REACH) : nullptr;
}

std::shared_ptr<Atm> GameEngine::nearestAtm() const
{
    return playerInT_ ? nearestOf<Atm>(gameCity_->getStops(), STOP_REACH) : nullptr;
}

std::shared_ptr<CourseSide::Stop> GameEngine::nearestStop() const
{
    return playerInT_ ? nearestOf<CourseSide::Stop>(gameCity_->getStops(), STOP_REACH)
                      : nullptr;
}


//Kävellen suoraan kohteeseen
QString GameEngine::startWalk(Interface::Location target)
{
    if (Interface::Location::calcDistance(playerInT_->giveLocation(), target) < STEP_LENGTH)
    {
        return "Olet jo perillä";
    }
    playerInT_->resetRoute();
    playerInT_->getInVechile(nullptr);
    playerInT_->setChosenLocation(target);
    playerInT_->setRouteVector(calculatePlayerRoute(playerInT_->giveLocation(), target));
    playerInT_->setIdle(false);
    return "";
}

//Lähin taksi/skootteri pelaajan läheltä (VEHICLE_REACH)
QString GameEngine::startVehicleJourney(const std::string& type,
                                        Interface::Location target)
{
    std::shared_ptr<Interface::IVehicle> nearest = nullptr;
    double best = -1;
    for (auto const& actor : gameCity_->getActors())
    {
        if (getSubClass(actor) != type)
        {
            continue;
        }
        double d = Interface::Location::calcDistance(actor->giveLocation(),
                                                     playerInT_->giveLocation());
        if (best < 0 || d < best)
        {
            best = d;
            nearest = std::dynamic_pointer_cast<Interface::IVehicle>(actor);
        }
    }
    QString name = (type == "taxi") ? "Taksia" : "Skootteria";
    if (nearest == nullptr)
    {
        return name + " ei ole kartalla";
    }
    if (best > VEHICLE_REACH)
    {
        return name + " ei ole lähellä (lähin " + QString::number(static_cast<int>(best))
                + " m, raja " + QString::number(VEHICLE_REACH) + " m)";
    }
    return startJourney(nearest, target);
}

//Matkustetaan taksilla tai skootterilla annettuun kohteeseen
QString GameEngine::startJourney (std::shared_ptr<Interface::IVehicle> vehicle,
                                  Interface::Location targetLocation)
{
    int maxPromille = 0;
    if (auto scooter = std::dynamic_pointer_cast<Scooter>(vehicle))
    {
        maxPromille = scooter->getMaxPromilleLevel();
        int battery = calculateBatteryUsage(scooter, targetLocation);
        if (scooter->getBatteryStatus() < battery)
        {
            return "Skootterin akku ei riitä (" + QString::number(scooter->getBatteryStatus())
                    + " / tarvitaan " + QString::number(battery) + ")";
        }
    }
    else if (auto taxi = std::dynamic_pointer_cast<Taxi>(vehicle))
    {
        maxPromille = taxi->getMaxPromilleLevel();
    }
    else
    {
        return "En tunnista kulkuneuvoa";
    }

    if (playerInT_->getDrunkness() > maxPromille)
    {
        return "Liian humalassa tälle kulkuneuvolle (humala "
                + QString::number(playerInT_->getDrunkness()) + ", raja "
                + QString::number(maxPromille) + ")";
    }
    double cost = calculateCost(vehicle, targetLocation);
    if (playerInT_->getCash() < cost)
    {
        return "Rahat eivät riitä: matka maksaa " + QString::number(cost, 'f', 2)
                + " €, käteistä " + QString::number(playerInT_->getCash(), 'f', 2) + " €";
    }

    playerInT_->resetRoute();
    playerInT_->getInVechile(vehicle);
    playerInT_->setChosenLocation(targetLocation);
    playerInT_->setRouteVector(calculatePlayerRoute(playerInT_->giveLocation(),
                                                    targetLocation));
    playerInT_->setIdle(false);
    return "";
}


// Onko bussin reitillä pysäkki from ja sen jälkeen to (tai mikä tahansa
// pysäkki, jos to on nullptr)
bool GameEngine::busServes(std::shared_ptr<CourseSide::Nysse> bus,
                           std::shared_ptr<CourseSide::Stop> from,
                           std::shared_ptr<CourseSide::Stop> to) const
{
    bool seenFrom = false;
    for (auto const& point : bus->getTimeRoute())
    {
        auto stop = point.second.second.lock();
        if (!seenFrom)
        {
            seenFrom = (stop != nullptr && stop == from);
        }
        else if (stop != nullptr && stop != from && (to == nullptr || stop == to))
        {
            return true;
        }
    }
    return false;
}

//Pelaaja menee lähimmälle pysäkille odottamaan bussia, joka kulkee kohdepysäkille
//(tai seuraavalle pysäkille, jos kohde ei ole pysäkki)
QString GameEngine::startNysseJourney(std::shared_ptr<CourseSide::Stop> targetStop)
{
    auto stop = nearestStop();
    if (stop == nullptr)
    {
        return "Lähellä ei ole bussipysäkkiä (raja " + QString::number(STOP_REACH) + " m)";
    }
    if (targetStop == stop)
    {
        return "Olet jo pysäkillä " + stop->getName();
    }
    if (playerInT_->getDrunkness() > NYSSE_MAX_DRUNKNESS)
    {
        return "Kuljettaja ei ota näin humalaista kyytiin";
    }
    if (playerInT_->getCash() < BUSS_FARE)
    {
        return "Bussilippuun (" + QString::number(BUSS_FARE) + " €) ei ole rahaa";
    }

    bool anyBus = false;
    for (auto const& actor : gameCity_->getActors())
    {
        auto bus = std::dynamic_pointer_cast<CourseSide::Nysse>(actor);
        if (bus != nullptr && !bus->isRemoved() && busServes(bus, stop, targetStop))
        {
            anyBus = true;
            break;
        }
    }
    if (!anyBus)
    {
        return "Yksikään liikenteessä oleva bussi ei kulje pysäkiltä " + stop->getName()
                + (targetStop ? " pysäkille " + targetStop->getName() : QString());
    }

    playerInT_->resetRoute();
    playerInT_->getInVechile(nullptr);
    playerInT_->move(stop->getLocation());
    playerInT_->setChosenLocation(stop->getLocation());
    playerInT_->setIdle(false);
    NysseTrip trip;
    trip.from = stop;
    trip.to = targetStop;
    nysseTrips_[playerInT_.get()] = trip;
    emit message("Odotetaan bussia pysäkillä " + stop->getName());
    return "";
}

void GameEngine::advanceNysseTrip(std::shared_ptr<Player> player)
{
    NysseTrip& trip = nysseTrips_[player.get()];

    if (trip.bus == nullptr)
    {
        // Odotetaan bussia, joka on pysäkillä ja kulkee kohteeseen
        for (auto const& actor : gameCity_->getActors())
        {
            auto bus = std::dynamic_pointer_cast<CourseSide::Nysse>(actor);
            if (bus == nullptr || bus->isRemoved() || bus->getStop().lock() != trip.from)
            {
                continue;
            }
            double d = Interface::Location::calcDistance(bus->giveLocation(),
                                                         trip.from->getLocation());
            if (d < GOAL_RADIUS && busServes(bus, trip.from, trip.to))
            {
                player->spendCash(BUSS_FARE);
                trip.bus = bus;
                emit message(QString::fromStdString(player->getName()) + " nousi linjan "
                             + QString::number(bus->getLine()) + " bussiin");
                return;
            }
        }
        if (++trip.waitedTicks > NYSSE_MAX_WAIT_TICKS)
        {
            emit message("Bussia ei tullut pysäkille " + trip.from->getName());
            nysseTrips_.erase(player.get());
            player->setIdle(true);
        }
        return;
    }

    // Bussin kyydissä
    bool busGone = trip.bus->isRemoved() || !gameCity_->findActor(trip.bus);
    if (busGone)
    {
        emit message("Bussi päätti ajonsa, " + QString::fromStdString(player->getName())
                     + " jäi pois");
        nysseTrips_.erase(player.get());
        player->setIdle(true);
        return;
    }
    player->move(trip.bus->giveLocation());
    gameCity_->actorMoved(player);

    auto current = trip.bus->getStop().lock();
    bool atTarget = (trip.to != nullptr) ? (current == trip.to)
                                         : (current != nullptr && current != trip.from);
    if (atTarget && Interface::Location::calcDistance(trip.bus->giveLocation(),
                                                      current->getLocation()) < GOAL_RADIUS)
    {
        player->move(current->getLocation());
        player->setChosenLocation(current->getLocation());
        emit message(QString::fromStdString(player->getName()) + " jäi pois pysäkillä "
                     + current->getName());
        nysseTrips_.erase(player.get());
        player->setIdle(true);
    }
}


QString GameEngine::enterNearestBar()
{
    auto bar = nearestBar();
    if (bar == nullptr)
    {
        return "Lähellä ei ole baaria (raja " + QString::number(STOP_REACH) + " m)";
    }
    if (playerInT_->getCash() < BEER_PRICE)
    {
        return "Tuoppiin (" + QString::number(BEER_PRICE) + " €) ei ole käteistä";
    }
    playerInT_->resetRoute();
    playerInT_->getInVechile(nullptr);
    playerInT_->move(bar->getLocation());
    playerInT_->setChosenLocation(bar->getLocation());
    playerInT_->spendCash(BEER_PRICE);
    playerInT_->drink(1);
    playerInT_->enterBar();
    playerInT_->setIdle(false);
    barTicks_[playerInT_.get()] = BAR_TICKS;

    QString name = QString::fromStdString(playerInT_->getName());
    if (bar->isPilotInBar())
    {
        // Helikopteri: heti maaliin, ei promillerajaa
        emit message(name + " löysi baarista helikopterilentäjän!");
        playerInT_->move(goalLocation_);
        gameCity_->actorMoved(playerInT_);
        endGame(name + " löysi baarista helikopterilentäjän ja lensi suoraan maaliin. "
                + name + " voitti!");
        return "";
    }
    emit message(name + ": hyvvee kaliaa! Humala " + QString::number(playerInT_->getDrunkness())
                 + "/" + QString::number(MAX_DRUNKNESS));
    checkDrunkness(playerInT_);
    return "";
}

QString GameEngine::useNearestAtm()
{
    auto atm = nearestAtm();
    if (atm == nullptr)
    {
        return "Lähellä ei ole pankkiautomaattia (raja " + QString::number(STOP_REACH) + " m)";
    }
    if (usedAtms_[playerInT_.get()].count(atm.get()) > 0)
    {
        return "Olet jo nostanut tästä automaatista";
    }
    int amount = std::min({ATM_MAX_WITHDRAW, playerInT_->getBank(), atm->getCash()});
    if (amount <= 0)
    {
        return atm->getCash() <= 0 ? "Automaatti on tyhjä" : "Tilillä ei ole rahaa";
    }
    playerInT_->withdrawCash(amount);
    atm->withdraw(amount);
    usedAtms_[playerInT_.get()].insert(atm.get());
    emit message(QString::fromStdString(playerInT_->getName()) + " nosti "
                 + QString::number(amount) + " €");
    return "";
}


//Liikuta pelaajaa reitillä
void GameEngine::movePlayer(std::shared_ptr<Player> player)
{
    player->takeStep(); //päivittää askeleet ja kustannukset

    unsigned int cSteps = static_cast<unsigned int>(player->getCurrentSteps());
    auto route = player->getRouteVector();

    // Reittivektorissa ei ole loppupistettä, ja nopeus voi hypätä yli:
    // vektorin lopussa siirrytään suoraan kohteeseen
    Interface::Location newLoc = (route != nullptr && cSteps < route->size())
            ? route->at(cSteps) : player->getChosenLocation();
    player->move(newLoc);
    // Kulkuneuvo liikkuu pelaajan mukana
    auto vehicle = player->inWhichVehicle();
    if (vehicle != nullptr)
    {
        vehicle->move(newLoc);
    }
    gameCity_->actorMoved(player);
}

void GameEngine::arrive(std::shared_ptr<Player> player)
{
    player->setIdle(true);
    player->getInVechile(nullptr); // kulkuneuvo jää kohteeseen
}

void GameEngine::checkGoal(std::shared_ptr<Player> player)
{
    if (!gameOver_ && Interface::Location::calcDistance(player->giveLocation(),
                                                        goalLocation_) <= GOAL_RADIUS)
    {
        endGame(QString::fromStdString(player->getName()) + " saavutti maalin ja voitti!");
    }
}

void GameEngine::checkDrunkness(std::shared_ptr<Player> player)
{
    if (player->getDrunkness() < MAX_DRUNKNESS || player->isRemoved())
    {
        return;
    }
    QString name = QString::fromStdString(player->getName());
    emit message("Noutaja haki pelaajan " + name);
    barTicks_.erase(player.get());
    nysseTrips_.erase(player.get());
    player->remove();

    int active = activePlayerCount();
    if (active == 0)
    {
        endGame(playerVec_.size() > 1 ? "Kaikki pelaajat noudettiin. Ei voittajaa."
                                      : "Noutaja haki pelaajan " + name + ". Peli päättyi.");
    }
    else if (active == 1 && playerVec_.size() > 1)
    {
        for (auto const& p : playerVec_)
        {
            if (!p->isRemoved())
            {
                endGame("Muut noudettiin. " + QString::fromStdString(p->getName())
                        + " voitti!");
            }
        }
    }
}

int GameEngine::activePlayerCount() const
{
    int count = 0;
    for (auto const& p : playerVec_)
    {
        if (!p->isRemoved())
        {
            count++;
        }
    }
    return count;
}

void GameEngine::endGame(QString text)
{
    if (gameOver_)
    {
        return;
    }
    gameOver_ = true;
    gameCity_->setGameOver(true);
    emit gameOver(text);
}


void GameEngine::onTheTick()
{
    if (gameOver_ || playerVec_.empty())
    {
        return;
    }

    // Liikkeellä olevat pelaajat etenevät
    for (auto const& player : playerVec_)
    {
        if (player->isRemoved())
        {
            continue;
        }
        Player* key = player.get();
        if (barTicks_.count(key) > 0)
        {
            if (--barTicks_[key] <= 0)
            {
                barTicks_.erase(key);
                player->exitBar();
                player->setIdle(true);
            }
        }
        else if (nysseTrips_.count(key) > 0)
        {
            advanceNysseTrip(player);
        }
        else if (!player->isIdle())
        {
            if (player->giveLocation() == player->getChosenLocation())
            {
                arrive(player);
            }
            else
            {
                movePlayer(player);
            }
        }
        checkGoal(player);
        if (gameOver_)
        {
            return;
        }
    }

    // Vuoro seuraavalle idle-pelaajalle (vuorojärjestyksessä)
    for (std::size_t k = 0; k < playerVec_.size(); k++)
    {
        std::size_t idx = (turnIndex_ + k) % playerVec_.size();
        auto candidate = playerVec_.at(idx);
        if (!candidate->isRemoved() && candidate->isIdle())
        {
            playerInT_ = candidate;
            turnIndex_ = (idx + 1) % playerVec_.size();
            emit nextTurn(playerInT_);
            return;
        }
    }
}


void GameEngine::addActorItems ()
{
    for (auto const& actor : gameCity_->getActors())
    {
        int aX = actor->giveLocation().giveX();
        int aY = actor->giveLocation().giveY();

        emit addActor(aX, aY, 0, actor);
    }
}

void GameEngine::addStaticItems()
{
    // Pysäkit, baarit ja automaatit ovat kaikki kaupungin pysähdyspaikkoja
    for (auto const& stop : gameCity_->getStops())
    {
        Interface::Location aLoc = stop->getLocation();
        emit addStaticItem(aLoc.giveX(), aLoc.giveY(), stop);
    }
}
