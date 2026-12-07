#ifndef GAMEENGINE_HH
#define GAMEENGINE_HH

#include "actors/player.hh"
#include "core/location.hh"
#include "actors/stop.hh"
#include "actors/nysse.hh"
#include "city.hh"
#include <QtDebug>
#include <map>
#include <set>

/**
 * @brief Pelin säännöt ja eteneminen.
 *
 * Peli etenee tikeittäin (MainWindow kutsuu onTheTick). Jokaisella tikillä
 * liikkeellä olevat pelaajat etenevät. Kun joku pelaaja on idle, peli
 * pysähtyy ja vuoro annetaan seuraavalle idle-pelaajalle (nextTurn).
 * Vuoron toiminnot (startWalk, startVehicleJourney, startNysseJourney,
 * enterNearestBar, useNearestAtm) palauttavat tyhjän merkkijonon, kun
 * toiminto onnistui, ja muuten virheilmoituksen.
 */
class GameEngine : public QObject
{
    Q_OBJECT
public:
    GameEngine(std::shared_ptr<Player> playerInTurn,
               std::shared_ptr<City> gameCity,
               Interface::Location goalLocation);

    ~GameEngine();

    void addPlayerVec(std::vector<std::shared_ptr<Player>> playerVec);
    void addActorItems();
    void addStaticItems();

    // Kartan synkronointia varten: kaupungin nykyiset toimijat ja pysähdyspaikat
    std::list<std::shared_ptr<Interface::IActor>> getActors() const;
    std::vector<std::shared_ptr<Interface::IStop>> getStops() const;

    Interface::Location getGoalLocation() const;
    std::shared_ptr<Player> getPlayerInTurn() const;
    std::vector<std::shared_ptr<Player>> getPlayers() const;
    bool isGameOver() const;

    // Vuoron toiminnot vuorossa olevalle pelaajalle
    QString startWalk(Interface::Location target);
    QString startVehicleJourney(const std::string& type, Interface::Location target);
    QString startNysseJourney(std::shared_ptr<CourseSide::Stop> targetStop);
    QString enterNearestBar();
    QString useNearestAtm();

    // Vuorossa olevan pelaajan lähellä olevat paikat (nullptr jos ei ole)
    std::shared_ptr<Bar> nearestBar() const;
    std::shared_ptr<Atm> nearestAtm() const;
    std::shared_ptr<CourseSide::Stop> nearestStop() const;

public slots:
    void onTheTick();

signals:
    void nextTurn(std::shared_ptr<Player>& player);
    void addStaticItem(int aX, int aY, std::shared_ptr<Interface::IStop> stop);
    void addActor(int aX, int aY, int type,
                  std::shared_ptr<Interface::IActor> actor);
    void message(QString text);
    void gameOver(QString text);

private:
    struct NysseTrip
    {
        std::shared_ptr<CourseSide::Stop> from;
        std::shared_ptr<CourseSide::Stop> to;   // nullptr = seuraava pysäkki
        std::shared_ptr<CourseSide::Nysse> bus; // nullptr = odotetaan
        int waitedTicks = 0;
    };

    QString startJourney(std::shared_ptr<Interface::IVehicle> vehicle,
                         Interface::Location targetLocation);
    double calculateCost(std::shared_ptr<Interface::IVehicle> vehicle,
                         Interface::Location targetLocation);
    int calculateBatteryUsage(std::shared_ptr<Scooter> scooter,
                              Interface::Location targetLocation);

    void movePlayer(std::shared_ptr<Player> player);
    void advanceNysseTrip(std::shared_ptr<Player> player);
    void arrive(std::shared_ptr<Player> player);
    void checkDrunkness(std::shared_ptr<Player> player);
    void checkGoal(std::shared_ptr<Player> player);
    void endGame(QString text);
    bool busServes(std::shared_ptr<CourseSide::Nysse> bus,
                   std::shared_ptr<CourseSide::Stop> from,
                   std::shared_ptr<CourseSide::Stop> to) const;
    int activePlayerCount() const;

    template <typename T>
    std::shared_ptr<T> nearestOf(const std::vector<std::shared_ptr<Interface::IStop>>& places,
                                 double reach) const;

    std::shared_ptr<Player> playerInT_;
    std::shared_ptr<City> gameCity_;
    Interface::Location goalLocation_;
    std::vector<std::shared_ptr<Player>> playerVec_;
    std::size_t turnIndex_ = 0;
    bool gameOver_ = false;

    std::map<Player*, NysseTrip> nysseTrips_;
    std::map<Player*, int> barTicks_;
    std::map<Player*, std::set<Atm*>> usedAtms_;
};
#endif // GAMEENGINE_HH
