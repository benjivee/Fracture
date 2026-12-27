#pragma once
// Ties everything together: window, input, fixed-step simulation, drawing.
#include "game/yard.h"
#include "platform/input.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/weather.h"
#include "game/disasters.h"
#include "game/outlines.h"
#include "game/digging.h"
#include "audio/sound.h"
#include "game/effects.h"
#include "game/recorder.h"
#include "game/work.h"
#include "render/renderer.h"
#include "tools/breaker.h"
#include "tools/arsenal.h"
#include "tools/builder.h"
#include "tools/grabber.h"
#include "tools/mender.h"
#include "tools/spawner.h"
#include <array>
#include <set>
#include <string>

struct ImFont;

namespace fr {

struct UserSettings {
    GraphicsSettings gfx;
    float fov = 75, sensitivity = 1.0f;
    bool showStats = true, showMap = true, invertY = false;
    int debris = 300;           // loose pieces kept
    float volume = 0.8f;
    bool muted = false;
    int weather = 0;            // what it was when the game was left
    bool weatherChanges = true;
    bool autoScale = true;      // lowers the drawing size when the picture is not smooth
};

class App {
public:
    App();
    void tick();                                 // one frame, or one step of loading
    void onKey(const std::string& code, bool down);
    void onLook(float dx, float dy);             // page pixels
    void onPoint(float x, float y);
    void onButton(int button, bool down);        // 0 left, 1 right
    void onWheel(float notches);
    void releaseKeys();
    void setMenu(bool open);
    void start();                                               // the player pressed Play
    enum class Door { Challenges, Map, Recordings };
    void openFromHome(Door to);                                 // one screen, without playing yet
    // From the page: what was typed, or null; the saved recordings, one by one; how saving went; the bytes of one, or null.
    void named(const char* name);
    void filmListed(double id, const char* name, float seconds, double bytes, const uint8_t* picture);
    void filmDone(bool ok);
    void filmRead(const uint8_t* data, size_t n);
    void goHome();                                              // leaves the game for the home page, and holds the world still
    void scene(const std::string& name);
    void unfreeze() { frozen_ = false; }
    std::string state() const;                   // JSON, read by the browser tests

private:
    enum class Pick { Tools, Vehicles, Disasters, Objects, Recordings };
    enum class Page { Tools, Spawn, Physics, Graphics, World, Controls };
    void frame(float dt, const Input& in);
    Input readInput(float dt);
    void adapt();
    void collect(std::vector<DrawItem>& out, float alpha, const Camera* eye = nullptr, bool all = false) const;     // eye: for a picture from there; all: also what it cannot see
    void drawTool(std::vector<DrawItem>& out, const Camera& cam) const;
    void drawAvatar(std::vector<DrawItem>& out, const Walker& w, const glm::vec3* grip = nullptr) const;     // grip: where the tool in the right hand is
    std::pair<glm::vec3, glm::quat> toolHand() const;     // in third person
    bool bare_ = false;       // no words on the screen, for pictures
    Grabber::Aim aim(float alpha) const;
    static glm::vec3 sunAt(float hour);
    glm::vec3 sunDirection() const { return sunAt(hour_); }
    void reset();
    void say(std::string text);
    void load();
    void save() const;
    // board.cpp: challenges and awards
    enum class Board { None, List, Result };
    enum class Tab { Challenges, Awards };
    void startChallenge(const Challenge& j);
    void leaveChallenge();                             // back to free play, with the player's own settings
    void openBoard(Board b);
    void workOn(float dt);                       // once a frame
    void closeChallenge();
    void watch();                                // looks for awards, a few times a second
    void award(const char* id);
    void keep();
    void arm();
    const Challenge* nextChallenge() const;
    void drawBoard();
    void boardKey(const std::string& code);
    bool chooseKey(const std::string& code);                 // in key_page.cpp: true while the Controls page waits for a new key
    void drawKeys(float full);
    void keepKeys();
    void drawResult();
    void drawChallenge();                              // the panel at the top of the screen
    void drawChallengePicker(float full);
    // driving.cpp
    bool board(ObjectId part);                   // gets into the vehicle this belongs to
    void getOut();
    void bring(VehicleKind k);                   // a new vehicle, and the player in it
    void parkVehicles();
    void driveInput(const Input& in, float dt);  // once a frame, in place of the tools
    void seat();                                 // every physics step, after it
    void showDriving(float dt);
    void drawVehicles(std::vector<DrawItem>& out, const std::vector<Garage::Vehicle>& all, const std::vector<Object>& objects, glm::vec3 eye, float alpha) const;
    void drawJets(std::vector<Dust>& dust, const std::vector<Garage::Vehicle>& all, const std::vector<Object>& objects, glm::vec3 eye, float alpha, float time) const;
    void drawDriving();                          // the panel with speed and condition
    ObjectId ownVehicle(const Grabber::Aim& now) const;   // a vehicle within reach
    // hearing.cpp
    void hear(float dt);                         // once a frame, after the physics
    void hush();
    void explore(float dt);                      // which region this is, and golden gears
    void drawFinds(std::vector<DrawItem>& out) const;
    void drawBolts(std::vector<DrawItem>& out) const;
    // disaster_view.cpp
    void startDisaster(Disasters::Kind k);
    void showDisasters(float dt);
    struct Doom {                                // what the disasters look like at one moment, in the game or in a replay
        const std::optional<Disasters::Tornado>& tornado;
        const std::vector<Disasters::Meteor>& meteors;
        const std::vector<Disasters::Nuke>& nukes;
        const std::vector<Disasters::Cloud>& clouds;
        const std::vector<glm::vec3>& scars;
    };
    void drawDisasters(std::vector<DrawItem>& out, std::vector<Dust>& dust, const Doom& x, float time, glm::vec3 eye) const;
    void drawNuclear(std::vector<DrawItem>& out, std::vector<Dust>& dust, const Doom& x, glm::vec3 eye) const;
    void drawFlash(const std::vector<Disasters::Cloud>& clouds, glm::vec3 eye);          // the white light of it, over the whole screen
    void drawAim(std::vector<DrawItem>& out) const;                                      // where a bomb would land
    void dropNuke();
    void hearDisasters();
    // slides_view.cpp
    void layWater();                             // the surfaces of the flood and the snow, for the graphics chip
    void layPits();                                          // pits_view.cpp
    void drawPits(std::vector<DrawItem>& out) const;
    void drawWater(std::vector<DrawItem>& out) const;
    void showSlides(float dt);
    void hearSlides();
    void disasterButtons(float full);            // in hud.cpp
    // replay.cpp
    enum class ShowView { Circle, Fly, Eyes };
    struct Canvas { int w, h; float pixels; };
    Walker walker() const;
    static constexpr int kFilm = -3, kLast = -2, kBest = -1;  // or else the number of a recording
    void openReplay(int which);
    void startRecording();
    void drawRecording(float y);
    void closeReplay();
    void seek(float to);
    void aimReplay(float dt, const Input& in);
    void replay(float dt, const Input& in);      // one frame, in place of the game
    void drawReplay();
    void replayButtons(float full);
    Canvas beginPage(float dt);                  // app.cpp: starts the interface of this frame
    void paint(const Camera& cam, const Canvas& page, float gloom);     // app.cpp: draws items_ and dust_
    // hud.cpp
    void styleUi();
    void drawHud(float dt);
    void drawMenu();
    void drawPicker();
    static constexpr float kResetHold = 0.8f;
    void drawMap();                                          // the small one in the corner
    void openMap();                                          // the big one (map.cpp)
    void drawWorldMap();
    void mapKey(const std::string& code);
    void mapPictures();                                      // the world from above, a piece a frame, and the chosen place
    void travel(const District::Place& p);
    std::string mapState() const;                            // for the browser tests
    void drawTools();
    void keyList(const char* keys, float low);
    void useTool(const Grabber::Aim& now);
    void take(Tool t);                           // puts a tool in the hand
    bool takeSet(int set);                       // a number key: the set, or the next tool of the set in hand
    void showFire(float dt);
    void drawArsenal(std::vector<DrawItem>& out) const;
    bool handTool(std::vector<DrawItem>& out, glm::vec3 hand, glm::quat turn) const;
    void count();

    UserSettings user_;
    int choosing_ = -1;                          // the Controls page: whose key is being changed, the key that was pressed for it, and why it cannot have it
    std::string wanted_, trouble_;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<Physics> physics_;
    std::unique_ptr<Player> player_;
    std::unique_ptr<Destruction> destruction_;   // before the physics goes, so it is destroyed first
    std::unique_ptr<Grabber> grabber_;
    std::unique_ptr<Breaker> breaker_;
    Effects effects_;
    Sound sound_;
    std::vector<Destruction::Blast> heardBlasts_;
    float rumble_ = 0, swing_ = 0, engine_ = 0.7f, fell_ = 0;     // for the sounds: what was going on in the last frame
    int placed_ = 0, standing_ = 0;
    bool leftFoot_ = false, told_ = false;
    size_t news_ = 0;
    std::unique_ptr<District> district_;
    std::unique_ptr<Builder> builder_;
    std::unique_ptr<Mender> mender_;
    std::unique_ptr<Fire> fire_;
    std::unique_ptr<Arsenal> arsenal_;
    std::unique_ptr<Garage> garage_;
    std::unique_ptr<Weather> weather_;
    std::unique_ptr<Disasters> disasters_;
    float gloom_ = 0;                            // how much a tornado darkens the sky
    size_t meteors_ = 0;
    size_t clouds_ = 0;
    float nextShot_ = 0;                         // of the gun of a vehicle, on the clock of the game
    Pick pick_ = Pick::Tools;                    // the page of the Q screen
    Recorder recorder_;
    std::optional<Playback> show_;               // the replay on the screen
    Effects shown_;                              // its dust and flames
    std::vector<Cue> showHums_;
    int humAt_ = 0, showSpeed_ = 0;
    int showing_ = kLast;
    // The gallery
    struct Saved { double id = 0; std::string name; float seconds = 0; double bytes = 0; Picture picture; };      // id: when it was saved, in milliseconds
    void openGallery();
    void askToSave(std::shared_ptr<const Recorder::Clip> clip, const std::string& name);
    void saveStep();
    void nextFilm();
    std::vector<Saved> saved_;
    std::shared_ptr<const Recorder::Clip> toSave_, keeping_, film_;
    std::string saveName_, filmName_;
    double renaming_ = 0, dropping_ = 0, opening_ = 0, filmId_ = 0;
    int saving_ = 0, backTo_ = 0;                // backTo_: when the replay closes, 1 = to the gallery, 2 = to the one opened from the home page
    Picture snap_;
    bool paused_ = false, justTaped_ = false;    // justTaped_: the newest recording has not been watched yet
    float freshBest_ = -1;                       // until then Y shows the biggest collapse, because it has just happened
    glm::vec4 showMid_{0};                       // what the camera circles, and how far around it things broke
    ShowView showView_ = ShowView::Circle;
    Camera showCam_;
    glm::vec2 orbit_{0}, showTurn_{0};           // yaw and pitch: of the circling camera round its middle, and of where it looks
    glm::vec3 flight_{0};
    float away_ = 40, lift_ = 0, showGloom_ = 0;
    std::unique_ptr<Water> water_;
    std::unique_ptr<Slides> slides_;
    std::unique_ptr<Digging> digging_;
    std::unique_ptr<dig::Pits> pits_;                        // the craters that are drawn: those of the world, or of a replay
    std::vector<dig::Hole> pitHoles_;
    std::vector<glm::ivec2> pitSeen_;
    std::vector<glm::ivec2> pitTiles_;                       // by the number of their mesh
    std::vector<float> pitFloors_;                           // how high the middle of each lies
    int laidLava_ = -1;
    const void* lavaFrom_ = nullptr;
    float eruptAge_ = -1, heardErupt_ = -1, heatIn_ = 0;    // of the recording; of what was heard last; how long the vehicle has stood in lava
    bool wasErupting_ = false;
    void layLava();
    void feelLava();
    void drawPlume(std::vector<DrawItem>& out, std::vector<Dust>& dust, float age, float time) const;
    bool surge_ = false;                           // the wave is in the picture, from the game or from a recording
    int laid_[2]{-1, -1};                                // the version of the water that is on the graphics chip; -2: one from a recording
    const void* laidFrom_[2]{};
    std::vector<Water::Splash> splashes_;       // to be heard
    float stroke_ = 0;
    const char* region_ = "";                    // where the player is, and how long ago that changed
    float regionTime_ = 99;
    float roofed_ = 0, under_ = 0, lookUp_ = 0;           // how much of a roof the player is under, for the sound of rain
    struct Thunder { glm::vec3 at; float wait; bool near; };
    std::vector<Thunder> thunder_;              // on its way: sound is slow
    std::array<Tool, 8> lastOf_{};              // the tool last used of each set
    float shake_ = 0, lookedAt_ = 0;            // lookedAt_: when the player last turned the camera
    ObjectId boardSoon_ = kNoObject;            // a vehicle just put down, to get into
    Garage::Where broughtTo_ = Garage::Where::Here;   // and where that was
    Player::View onFootView_ = Player::View::First;   // the view to go back to after driving
    std::optional<Builder::Ghost> ghost_;
    std::vector<Outline> outlines_;              // per building: its shape on the maps
    std::vector<int> whole_;                     // per building: parts still as they were built
    int near_ = -1, recount_ = 0;                // the building the player is at
    Tool tool_ = Tool::Hammer;
    PhysicsSettings phys_;
    ImFont* font_ = nullptr;

    bool loading_ = true, started_ = false, frozen_ = false, menu_ = false, slow_ = false, quick_ = false;     // quick_: the open menu is the small picker
    bool atHome_ = false, fromHome_ = false;                      // on the home page after playing; a screen opened from there
    bool ducked_ = false;                                       // a tap on Ctrl crouches until the next one
    double duckedAt_ = 0;
    Page page_ = Page::Tools;
    int item_ = 0, mat_ = 2;
    float scale_ = 1.0f, hour_ = 9.4f, clock_ = 0, bank_ = 0, alpha_ = 1, fps_ = 60, worst_ = 0, physMs_ = 0;
    bool dayCycle_ = false;

    Career career_;
    Work work_;
    Career::Result result_;
    Board board_ = Board::None;
    bool map_ = false, mapGo_ = false, mapKeyed_ = false;     // the map is open; Enter was pressed on it; the keys chose last
    float mapZoom_ = 1;                                      // 1 shows the whole world
    glm::vec2 mapMid_{0}, mapMouse_{-1}, mapHold_{-9}, mapHeld_{0};      // mapHeld_: the spot in the world that stays under the pointer, at mapHold_, while zooming
    int mapPick_ = -1;                                       // the place chosen with the keys, or under the pointer
    std::vector<glm::vec2> mapPins_;                         // where they are drawn, on the screen
    static constexpr glm::ivec2 kPieces{8, 4};
    std::array<Picture, 32> mapPieces_{};                    // the world from above
    int mapFresh_ = 0;                                       // how many of them show the world as it is now
    std::vector<DrawItem> mapItems_;
    Picture mapShot_;                                        // the place that is pointed at
    std::string mapShotOf_, mapShotWanted_;
    Camera mapShotFrom_;
    glm::vec4 mapView_{0};                                   // world x and z at the left top, pixels per metre
    Tab boardTab_ = Tab::Challenges;
    std::string chosen_ = "sixty";               // the challenge shown on the board
    struct Own { float hammer, charge, brittle, strength; PhysicsSettings phys; };
    std::optional<Own> own_;                     // the free play settings, while a challenge uses its own
    bool acted_ = false, kept_ = true, enter_ = false, scrollTo_ = false, sure_ = false;     // enter_: Enter was pressed on the board
    float workTime_ = 0, sinceCrane_ = 1e9f, boardTime_ = 0;
    int built_ = 0, gatehouse_ = -1, cars_ = -1, parkedCars_ = 0;
    std::vector<int> lowest_;                    // per building: the fewest whole parts since the last rebuild
    std::vector<ObjectId> pumps_;
    std::vector<std::pair<float, int>> losses_;  // when, and how many parts were gone
    std::vector<std::string> toasts_;            // awards to show
    float toastTime_ = 0;
    std::string message_;
    float messageTime_ = 0;
    std::vector<DrawItem> items_;
    std::vector<Dust> dust_;
    std::vector<float> frameTimes_;
    std::set<std::string> down_, tapped_;        // keys held now, and pressed since the last frame
    Input next_;                                 // presses since the last frame
    glm::vec2 point_{-1};
    double last_ = 0;
    float wheel_ = 0, turnTime_ = 0, resetTime_ = 0, nextScroll_ = 0, autoShare_ = 1, roof_ = 1;
    int smooth_ = 0, calm_ = 0;
    float rush_ = 0;                                         // 0 to 1: how much a fast jet widens the view
};
} // namespace fr
