#include "settingsdialog.hh"
#include "mainwindow.h"
#include "setboard.hh"
#include "ui_mainwindow.h"
#include "QTime"
#include "gameengine.hh"
#include <QApplication>
#include <QCheckBox>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsPixmapItem>
#include <QLayout>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QProcess>
#include <QStatusBar>
#include <QWidget>


namespace {
// Humalatason (0-5) muotokuva
const char* const PORTRAITS[] = {
    ":/graphics/0prom_small2.png", ":/graphics/1prom_small.png",
    ":/graphics/2prom_small.png",  ":/graphics/3prom_small.png",
    ":/graphics/4prom__small.png", ":/graphics/5prom_small.png"
};

const char* const RULES =
        "Tavoite: ehdi ensimmäisenä punaisella X:llä merkittyyn maaliin.\n\n"
        "Vuorollasi valitse määränpää kartalta (pysäkki, baari, automaatti tai "
        "mikä tahansa kohta) ja kulkutapa, ja paina Move.\n"
        "• Kävely: hidas ja ilmainen, ei promillerajaa.\n"
        "• Taksi: nopea ja kallis, sallii humalan 4 asti. Taksin pitää olla 200 m "
        "säteellä.\n"
        "• Skootteri: kohtalainen nopeus ja hinta, humalaraja 1, akku rajoittaa matkaa.\n"
        "• Nysse: mene pysäkin lähelle (200 m). Bussi vie valitsemallesi pysäkille "
        "tai seuraavalle pysäkille. Lippu 5 €, humalaraja 3.\n\n"
        "Enter bar: tuoppi 6 €, humala nousee. Yhdessä baarissa istuu helikopterilentäjä, "
        "joka lentää sinut suoraan maaliin. Humalassa 5 tulee noutaja.\n"
        "Withdraw cash: nosta lähimmästä pankkiautomaatista (kerran / automaatti, "
        "enintään 100 €).";
}


MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),

    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    ui->StartButton->setDisabled(true);
    setTurnControlsEnabled(false);
    loadImages();

    QAction* rules = new QAction("Säännöt", this);
    connect(rules, &QAction::triggered, this, &MainWindow::showRules);
    ui->menuHelp->addAction(rules);
    statusBar()->showMessage("Aseta pelaajat (SETTINGS) ja aloita (START GAME)");
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setSize(int w, int h)
{
    width_ = w;
    height_ = h;
}

void MainWindow::setTick(int t)
{
    tick_ = t;
}

void MainWindow::setTimer()
{
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::tickClock);
    timer->start(tick_);

    // Kartan päivitys omalla ajastimellaan: bussit liikkuvat (Logicin ajastin)
    // myös silloin, kun peli odottaa pelaajan siirtoa
    if (renderTimer_ == nullptr)
    {
        renderTimer_ = new QTimer(this);
        connect(renderTimer_, &QTimer::timeout, map_scene, &QGraphicsScene::advance);
        connect(renderTimer_, &QTimer::timeout, this, &MainWindow::updateActors);
        renderTimer_->start(100);
    }

    ui->travelTimeLcd->setPalette(Qt::red);
    eTime_.start();
}


void MainWindow::tickClock()
{
    int tSeconds = static_cast<int>(eTime_.elapsed() / 1000);
    QString elapsed = QString("%1:%2").arg((tSeconds / 60) % 60, 2, 10, QChar('0'))
                                      .arg(tSeconds % 60, 2, 10, QChar('0'));
    ui->travelTimeLcd->display(elapsed);

    if (engine_ != nullptr)
    {
        engine_->onTheTick();
    }
}

void MainWindow::mouseClicked(std::shared_ptr<Interface::IStop> place)
{
    destination_ = place;
    hasPointDestination_ = false;
    if (destinationMarker_ != nullptr)
    {
        destinationMarker_->setVisible(false);
    }
    QString name = place->getName();
    if (std::dynamic_pointer_cast<CourseSide::Stop>(place) != nullptr)
    {
        name = "Pysäkki " + name;
    }
    ui->DestinationValueLabel->setText(name);
    updateMoveButton();
}

void MainWindow::setPointDestination(int x, int y)
{
    destination_ = nullptr;
    hasPointDestination_ = true;
    pointDestination_.setXY(x, y);
    ui->DestinationValueLabel->setText(QString("Piste (%1, %2)").arg(x).arg(y));

    if (destinationMarker_ == nullptr)
    {
        QGraphicsEllipseItem* marker = map_scene->addEllipse(-5, -5, 10, 10,
                                                             QPen(Qt::blue, 2));
        marker->setZValue(10);
        destinationMarker_ = marker;
    }
    destinationMarker_->setPos(x, y);
    destinationMarker_->setVisible(true);
    updateMoveButton();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (map_scene != nullptr && watched == ui->mapView->viewport()
            && event->type() == QEvent::MouseButtonPress)
    {
        QMouseEvent* mouse = static_cast<QMouseEvent*>(event);
        QPointF scenePos = ui->mapView->mapToScene(mouse->pos());
        // Paikan (pysäkki, baari, automaatti) klikkauksen hoitaa LocationItem
        for (QGraphicsItem* item : map_scene->items(scenePos))
        {
            if (dynamic_cast<LocationItem*>(item) != nullptr)
            {
                return false;
            }
        }
        if (map_scene->sceneRect().contains(scenePos))
        {
            setPointDestination(static_cast<int>(scenePos.x()),
                                static_cast<int>(scenePos.y()));
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::newTurn(std::shared_ptr<Player> &player)
{
    playerInTurn_ = player;
    timer->stop();
    setTurnControlsEnabled(true);
    updatePlayerPanels();
    statusBar()->showMessage("Vuorossa: " + QString::fromStdString(player->getName()));
}

void MainWindow::showMessage(QString text)
{
    statusBar()->showMessage(text, 8000);
}

void MainWindow::onGameOver(QString text)
{
    if (timer != nullptr)
    {
        timer->stop();
    }
    setTurnControlsEnabled(false);
    updatePlayerPanels();
    statusBar()->showMessage(text);
    QMessageBox::information(this, "Peli päättyi", text + "\n\nUusi peli: NEW GAME");
}

void MainWindow::setTurnControlsEnabled(bool enabled)
{
    ui->WalkCheckBox->setEnabled(enabled);
    ui->NysseCheckBox->setEnabled(enabled);
    ui->TaxiCheckBox->setEnabled(enabled);
    ui->ScooterCheckBox->setEnabled(enabled);
    bool canAct = enabled && engine_ != nullptr && !engine_->isGameOver();
    ui->EnterBarPushButton->setEnabled(canAct && engine_->nearestBar() != nullptr);
    ui->WithdrawPushButton_2->setEnabled(canAct && engine_->nearestAtm() != nullptr);
    if (enabled)
    {
        updateMoveButton();
    }
    else
    {
        ui->MovePushButton->setEnabled(false);
    }
}

void MainWindow::updateMoveButton()
{
    bool modeChosen = ui->WalkCheckBox->isChecked() || ui->NysseCheckBox->isChecked()
            || ui->TaxiCheckBox->isChecked() || ui->ScooterCheckBox->isChecked();
    // Nysse vie seuraavalle pysäkille myös ilman valittua määränpäätä
    bool hasDestination = destination_ != nullptr || hasPointDestination_
            || ui->NysseCheckBox->isChecked();
    bool myTurn = playerInTurn_ != nullptr && playerInTurn_->isIdle()
            && ui->WalkCheckBox->isEnabled();
    ui->MovePushButton->setEnabled(modeChosen && hasDestination && myTurn);
}

void MainWindow::resumeGame()
{
    setTurnControlsEnabled(false);
    updatePlayerPanels();
    timer->start(tick_);
}


void MainWindow::addActor(int locX, int locY, int type, std::shared_ptr<Interface::IActor> actor)
{
    if (actor != nullptr && actorItems_.count(actor.get()) > 0)
    {
        return; // on jo kartalla
    }
    std::shared_ptr<QImage> img = getActorImage(actor);
    ActorItem* nActor = new ActorItem(locX, locY, type, img, actor);
    actors_.push_back(nActor);
    if (actor != nullptr)
    {
        actorItems_[actor.get()] = nActor;
    }
    if (std::dynamic_pointer_cast<Player>(actor) != nullptr)
    {
        nActor->setZValue(5); // pelaajat muiden päällä
    }
    map_scene->addItem(nActor);
    last_ = nActor;
}

void MainWindow::syncActorItems()
{
    if (engine_ == nullptr || map_scene == nullptr)
    {
        return;
    }
    std::set<Interface::IActor*> alive;
    for (auto const& actor : engine_->getActors())
    {
        // Matkustajia ei piirretä, joten niille ei luoda kuvakkeita
        if (actor == nullptr || actor->isRemoved() ||
            std::dynamic_pointer_cast<CourseSide::Passenger>(actor) != nullptr)
        {
            continue;
        }
        alive.insert(actor.get());
        if (actorItems_.count(actor.get()) == 0)
        {
            Interface::Location loc = actor->giveLocation();
            addActor(loc.giveX(), loc.giveY(), 0, actor);
        }
    }
    // Poistetaan kuvakkeet toimijoilta, jotka on poistettu kaupungista
    for (auto it = actorItems_.begin(); it != actorItems_.end(); )
    {
        if (alive.count(it->first) == 0)
        {
            ActorItem* item = it->second;
            actors_.removeAll(item);
            if (last_ == item)
            {
                last_ = nullptr;
            }
            map_scene->removeItem(item);
            delete item;
            it = actorItems_.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void MainWindow::addStaticItem(int locX, int locY, std::shared_ptr<Interface::IStop> place)
{
    std::shared_ptr<QImage> img = getPlaceImage(place);
    LocationItem* nPlace = new LocationItem( nullptr, locX, locY, 2, img, place);
    QObject::connect(nPlace,&LocationItem::itemClicked, this, &MainWindow::mouseClicked);
    places_.push_back(nPlace);
    map_scene->addItem(nPlace);
}

void MainWindow::updateCoords(int nX, int nY)
{
    if (last_ != nullptr)
    {
        last_->setCoord(nX, nY);
    }
}

void MainWindow::updateActors()
{
    syncActorItems();

    for( int i = 0; i < actors_.size();i++)
    {
        actors_.at(i)->updateCoords();
    }
    updatePlayerPanels();
}

void MainWindow::setPicture(QImage &img)
{

    QGraphicsScene* mapScene = new QGraphicsScene;
    mapScene->setSceneRect(0,0,500,500);
    mapScene->setBackgroundBrush(img);
    ui->mapView->setScene(mapScene);
    ui->mapView->viewport()->installEventFilter(this);
    map_scene = mapScene;

}

void MainWindow::createPlayerPortraits()
{
    //Adding space to mainwindow for portraits based on player count
    this->setFixedWidth((820 + 150*playerCount_)-150);
    ui->horizontalLayout->setSizeConstraint(QLayout::SetFixedSize);

    //going through all players to create individual portraits
    for (auto const& player : engine_->getPlayers())
    {
        //Widget that will contain all player info
        QWidget* playerLayoutWidget = new QWidget;
        playerLayoutWidget->setMaximumSize(300, 300);
        playerLayoutWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);

        PlayerPanel panel;
        panel.player = player;
        panel.name = new QLabel;
        panel.cash = new QLabel;
        panel.bank = new QLabel;
        panel.drunkness = new QLabel;
        panel.shownLevel = -1;

        //Portrait for player image, background in player's colour
        panel.portrait = new QGraphicsScene(this);
        panel.portrait->setSceneRect(0,0,120,120);
        std::string color = player->getColour();
        if(color == "Red")
        {
            panel.portrait->setBackgroundBrush(Qt::red);
        }
        else if(color == "Blue")
        {
            panel.portrait->setBackgroundBrush(Qt::blue);
        }
        else if(color == "Green")
        {
            panel.portrait->setBackgroundBrush(Qt::green);
        }
        else if(color == "Yellow")
        {
            panel.portrait->setBackgroundBrush(Qt::yellow);
        }
        QGraphicsView* portraitView = new QGraphicsView;
        portraitView->setSceneRect(0,0,120,120);
        portraitView->setScene(panel.portrait);

        //Vertical layout for labels and portrait
        QVBoxLayout* vLayout = new QVBoxLayout;
        vLayout->addWidget(panel.name);
        vLayout->addWidget(panel.cash);
        vLayout->addWidget(panel.bank);
        vLayout->addWidget(panel.drunkness);
        vLayout->addWidget(portraitView);
        playerLayoutWidget->setLayout(vLayout);
        ui->horizontalLayout->addWidget(playerLayoutWidget);
        panels_.push_back(panel);
    }
    updatePlayerPanels();
}

void MainWindow::updatePlayerPanels()
{
    for (auto& panel : panels_)
    {
        auto const& player = panel.player;
        QString name = QString::fromStdString(player->getName());
        if (player->isRemoved())
        {
            name += " (noudettu)";
        }
        else if (player == playerInTurn_ && player->isIdle()
                 && engine_ != nullptr && !engine_->isGameOver())
        {
            name = "▶ " + name;
        }
        panel.name->setText(name);
        panel.cash->setText("Cash: " + QString::number(player->getCash(), 'f', 2) + " €");
        panel.bank->setText("Bank: " + QString::number(player->getBank()) + " €");
        panel.drunkness->setText("Drunkness: " + QString::number(player->getDrunkness())
                                 + "/" + QString::number(MAX_DRUNKNESS));

        int level = std::max(0, std::min(player->getDrunkness(), MAX_DRUNKNESS));
        if (level != panel.shownLevel)
        {
            panel.portrait->clear();
            QPixmap pixmap(PORTRAITS[level]);
            QGraphicsPixmapItem* face = panel.portrait->addPixmap(
                        pixmap.scaled(120, 120, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            face->setPos((120 - face->boundingRect().width()) / 2,
                         (120 - face->boundingRect().height()) / 2);
            panel.shownLevel = level;
        }
    }
}

void MainWindow::on_SettingsButton_clicked()
{
    settingsDialog sDialog;
    sDialog.setModal(true);
    connect(&sDialog, &settingsDialog::settingsSet, this, &MainWindow::savePlayerInfo);
    sDialog.exec();
}

void MainWindow::on_StartButton_clicked()
{
    if (engine_ == nullptr)
    {
        return;
    }
    setTimer();
    createPlayerPortraits();
    ui->StartButton->setDisabled(true);
    ui->SettingsButton->setDisabled(true);
    statusBar()->showMessage("Peli alkoi! Maali on punainen X.", 5000);
}

void MainWindow::savePlayerInfo(int playerCount, std::vector<std::pair<std::string, std::string> > playerSpecs)
{
    if (playerSpecs.empty() || engine_ != nullptr)
    {
        return;
    }
    playerCount_ = playerCount;
    playerSpecs_ = playerSpecs;
    engine_ = createPlayers(playerSpecs_);

    connect(engine_.get(), &GameEngine::addActor, this, &MainWindow::addActor);
    connect(engine_.get(), &GameEngine::addStaticItem, this, &MainWindow::addStaticItem);
    connect(engine_.get(), &GameEngine::nextTurn, this, &MainWindow::newTurn);
    connect(engine_.get(), &GameEngine::message, this, &MainWindow::showMessage);
    connect(engine_.get(), &GameEngine::gameOver, this, &MainWindow::onGameOver);

    // Pysäkit, baarit ja automaatit sekä alkutilanteen toimijat kartalle
    engine_->addStaticItems();
    engine_->addActorItems();

    // Maali punaisella X:llä
    Interface::Location goal = engine_->getGoalLocation();
    QPen goalPen(Qt::red, 4);
    QGraphicsLineItem* l1 = map_scene->addLine(-8, -8, 8, 8, goalPen);
    QGraphicsLineItem* l2 = map_scene->addLine(-8, 8, 8, -8, goalPen);
    for (QGraphicsLineItem* l : {l1, l2})
    {
        l->setPos(goal.giveX(), goal.giveY());
        l->setZValue(8);
        l->setToolTip("Maali");
    }

    ui->StartButton->setEnabled(true);
    ui->SettingsButton->setDisabled(true);
    statusBar()->showMessage("Pelaajat valmiina, paina START GAME");
}

std::shared_ptr<QImage> MainWindow::getActorImage(std::shared_ptr<Interface::IActor> actor)
{
    //Actors
    if (std::dynamic_pointer_cast<Taxi>(actor) != 0){
        return taxiImg_;
    }
    else if (std::dynamic_pointer_cast<Scooter>(actor) != 0){
        return scooterImg_;
    }
    else if (std::dynamic_pointer_cast<CourseSide::Nysse>(actor) != 0){
        return nysseImg_;
    }
    else if (std::dynamic_pointer_cast<Player>(actor) != 0){
        return walkImg_;
    }
    else if (std::dynamic_pointer_cast<CourseSide::Passenger>(actor) != 0){
        return barImg_;
    }
    else return nullptr;
}

std::shared_ptr<QImage> MainWindow::getPlaceImage(std::shared_ptr<Interface::IStop> place)
{
    //Places
    if (std::dynamic_pointer_cast<Atm>(place) != 0){
        return atmImg_;
    }
    else if (std::dynamic_pointer_cast<Bar>(place) != 0){
        return barImg_;
    }
    else return stopImg_;
}

void MainWindow::loadImages()
{
    nysseImg_ = std::make_shared<QImage> (QImage(":/graphics/nysse_icon.png"));
    taxiImg_= std::make_shared<QImage> (QImage(":/graphics/taxi_icon.png"));
    scooterImg_= std::make_shared<QImage> (QImage(":/graphics/scooter_icon.png"));
    walkImg_= std::make_shared<QImage> (QImage(":/graphics/walk_or_passenger_icon.png"));
    barImg_= std::make_shared<QImage> (QImage(":/graphics/bar_icon_2.png"));
    // Automaatille ei ole kuvaketta: LocationItem piirtää sen itse
    atmImg_ = nullptr;
    stopImg_ = std::make_shared<QImage> (QImage(":/graphics/bus_stop_file_2.png"));
}

void MainWindow::on_MovePushButton_clicked()
{
    if (engine_ == nullptr || playerInTurn_ == nullptr)
    {
        return;
    }
    QString error;
    if (ui->NysseCheckBox->isChecked())
    {
        // Kohteena valittu pysäkki tai seuraava pysäkki
        error = engine_->startNysseJourney(
                    std::dynamic_pointer_cast<CourseSide::Stop>(destination_));
    }
    else
    {
        if (destination_ == nullptr && !hasPointDestination_)
        {
            showMessage("Valitse ensin määränpää kartalta");
            return;
        }
        Interface::Location target = destination_ ? destination_->getLocation()
                                                  : pointDestination_;
        if (ui->WalkCheckBox->isChecked())
        {
            error = engine_->startWalk(target);
        }
        else if (ui->TaxiCheckBox->isChecked())
        {
            error = engine_->startVehicleJourney("taxi", target);
        }
        else if (ui->ScooterCheckBox->isChecked())
        {
            error = engine_->startVehicleJourney("scooter", target);
        }
        else
        {
            error = "Valitse kulkutapa";
        }
    }
    if (!error.isEmpty())
    {
        showMessage(error);
        return;
    }
    if (!ui->NysseCheckBox->isChecked())
    {
        showMessage(QString::fromStdString(playerInTurn_->getName()) + " lähti matkaan: "
                    + ui->DestinationValueLabel->text());
    }
    resumeGame();
}

// Kulkutavoista vain yksi kerrallaan
void MainWindow::chooseMode(QCheckBox* chosen, bool checked)
{
    if (checked)
    {
        for (QCheckBox* box : {ui->WalkCheckBox, ui->NysseCheckBox,
                               ui->TaxiCheckBox, ui->ScooterCheckBox})
        {
            if (box != chosen)
            {
                box->setChecked(false);
            }
        }
    }
    updateMoveButton();
}

void MainWindow::on_WalkCheckBox_toggled(bool checked)
{
    chooseMode(ui->WalkCheckBox, checked);
}

void MainWindow::on_NysseCheckBox_toggled(bool checked)
{
    chooseMode(ui->NysseCheckBox, checked);
}

void MainWindow::on_TaxiCheckBox_toggled(bool checked)
{
    chooseMode(ui->TaxiCheckBox, checked);
}

void MainWindow::on_ScooterCheckBox_toggled(bool checked)
{
    chooseMode(ui->ScooterCheckBox, checked);
}

void MainWindow::on_EnterBarPushButton_clicked()
{
    if (engine_ == nullptr)
    {
        return;
    }
    QString error = engine_->enterNearestBar();
    if (!error.isEmpty())
    {
        showMessage(error);
        return;
    }
    if (!engine_->isGameOver())
    {
        resumeGame();
    }
}

void MainWindow::on_WithdrawPushButton_2_clicked()
{
    if (engine_ == nullptr)
    {
        return;
    }
    QString error = engine_->useNearestAtm();
    if (!error.isEmpty())
    {
        showMessage(error);
        return;
    }
    // Automaatin käyttö on vuoron toiminto: vuoro siirtyy
    resumeGame();
}

void MainWindow::on_endTurn_clicked()
{
    // NEW GAME: käynnistetään ohjelma uudelleen puhtaalta pöydältä
    QProcess::startDetached(QCoreApplication::applicationFilePath(), QStringList());
    qApp->quit();
}

void MainWindow::on_quitGame_clicked()
{
    qApp->quit();
}

void MainWindow::showRules()
{
    QMessageBox::information(this, "Säännöt", RULES);
}
