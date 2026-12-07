
//#include "test_func_runs.h"
#include "creategame.hh"
#include "city.hh"
#include "setboard.hh"
#include "gameengine.hh"
#include <cstdlib>
#include <ctime>
//#include "statistics.hh"


namespace Interface {


std::shared_ptr<Interface::ICity> createGame()

{   //joka pelille oma satunnainen kartta ja maali
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    //luodaan pelin oliot
    std::shared_ptr<City> cityPtr = std::make_shared<City> ();
    std::shared_ptr<Interface::ICity> icityPtr = cityPtr;
    std::shared_ptr<CourseSide::Logic> game_ptr = std::make_shared<CourseSide::Logic> ();
    std::shared_ptr<QTime> gameClk = std::make_shared<QTime> (0,0,0);

    cityPtr->setGameClock(gameClk);
    cityPtr->setGame(game_ptr);

    game_ptr->fileConfig();
    game_ptr->takeCity(icityPtr);
    game_ptr->finalizeGameStart();

    initScreen(icityPtr);
    createAtmsBars();
    createTaxisScooters();
    clearPassengers();

    initScreen(icityPtr);

    return icityPtr;

}
}
