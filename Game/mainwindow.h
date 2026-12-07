#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "interfaces/iactor.hh"
#include "interfaces/istop.hh"
#include "actoritem.hh"
#include "staticitem.hh"
#include "actors/player.hh"
#include "graphics/simpleactoritem.hh"
#include "core/location.hh"
#include "locationitem.hh"
#include "gameengine.hh"

#include <QGraphicsView>
#include <QMainWindow>
#include <QGraphicsScene>
#include <QLabel>
#include <QCheckBox>
#include <QTimer>
#include <QElapsedTimer>
#include <memory>
#include <QVector>
#include <map>
#include <set>
#include <QDebug>

namespace Ui {

class MainWindow;
}


class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    virtual ~MainWindow();
    std::shared_ptr<GameEngine> engine_;

    void setSize(int w, int h);
    void setTick(int t);
    void setTimer();

    void updateCoords(int nX, int nY);
    //Function to update item positions on the map
    void updateActors();
    //Sets the background map
    void setPicture(QImage &img);
    void createPlayerPortraits();
    //Loads icons for items and assigns pointers to them
    void loadImages();
    void tickClock();

protected:
    // Kartan klikkaus tyhjään kohtaan valitsee määränpääksi pisteen
    bool eventFilter(QObject *watched, QEvent *event) override;

public slots:

    //Function to add buses and players to the map
    void addActor(int locX, int locY, int type = 0, std::shared_ptr<Interface::IActor> actor = nullptr);
    //Function to add bars, atms and stops to the map
    void addStaticItem(int locX, int locY, std::shared_ptr<Interface::IStop> place = nullptr);

    void mouseClicked(std::shared_ptr<Interface::IStop> place);
    void newTurn(std::shared_ptr<Player>& player);
    void showMessage(QString text);
    void onGameOver(QString text);

private slots:

    //Opens settings dialog
    void on_SettingsButton_clicked();
    //Starts gameclock and the game
    void on_StartButton_clicked();
    //gets information from settings dialog
    void savePlayerInfo(int playerCount, std::vector<std::pair<std::string, std::string>> playerSpecs);

    std::shared_ptr<QImage> getActorImage(std::shared_ptr<Interface::IActor> actor = nullptr);

    std::shared_ptr<QImage> getPlaceImage(std::shared_ptr<Interface::IStop> place = nullptr);

    void on_MovePushButton_clicked();

    void on_WalkCheckBox_toggled(bool checked);

    void on_NysseCheckBox_toggled(bool checked);

    void on_TaxiCheckBox_toggled(bool checked);

    void on_ScooterCheckBox_toggled(bool checked);

    void on_EnterBarPushButton_clicked();

    void on_WithdrawPushButton_2_clicked();

    // NEW GAME ja QUIT GAME
    void on_endTurn_clicked();
    void on_quitGame_clicked();

private:
    struct PlayerPanel
    {
        std::shared_ptr<Player> player;
        QLabel* name;
        QLabel* cash;
        QLabel* bank;
        QLabel* drunkness;
        QGraphicsScene* portrait;
        int shownLevel;
    };

    void chooseMode(QCheckBox* chosen, bool checked);
    void setTurnControlsEnabled(bool enabled);
    void updateMoveButton();
    void resumeGame();
    void updatePlayerPanels();
    void syncActorItems();
    void setPointDestination(int x, int y);
    void showRules();

    Ui::MainWindow *ui;
    QGraphicsScene *map_scene = nullptr;
    QTimer *timer = nullptr;
    QTimer *renderTimer_ = nullptr;
    QVector<ActorItem*> actors_;
    // Toimija -> sen kuvake kartalla, jotta Logicin lisäämät/poistamat bussit
    // saadaan synkronoitua kartalle
    std::map<Interface::IActor*, ActorItem*> actorItems_;
    QVector<LocationItem*> places_;
    CourseSide::SimpleActorItem* last_ = nullptr;
    QGraphicsItem* destinationMarker_ = nullptr;
    std::vector<PlayerPanel> panels_;

    int width_ = 500; //pxls
    int height_ = 500;
    int tick_ = 100; //ms, pelaaja etenee kulkutavan nopeuden verran askelia per tikki

    int playerCount_ = 0;
    std::vector<std::pair<std::string, std::string>> playerSpecs_;
    std::shared_ptr<Player> playerInTurn_;
    // Määränpää: kartan paikka (pysäkki/baari/automaatti) tai vapaa piste
    std::shared_ptr<Interface::IStop> destination_;
    bool hasPointDestination_ = false;
    Interface::Location pointDestination_;

    //actor images
    std::shared_ptr<QImage> nysseImg_;
    std::shared_ptr<QImage> taxiImg_;
    std::shared_ptr<QImage> walkImg_;
    std::shared_ptr<QImage> scooterImg_;
    //place images
    std::shared_ptr<QImage> barImg_;
    std::shared_ptr<QImage> atmImg_;
    std::shared_ptr<QImage> stopImg_;

    QElapsedTimer eTime_;
};

#endif // MAINWINDOW_H
