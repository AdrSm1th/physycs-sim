#pragma once

#include <SFML/Graphics.hpp>
#include <string>

#include "Camera2D.h"
#include "Spring.h"
#include "Tools.h"
#include "Vec2.h"
#include "World.h"

struct Input {
    bool toggleDebug = false;
    bool togglePause = false;
    bool toggleGtid = false;
    bool reset = false;
    bool stepOnce = false;
    bool selectQuery = false;

    bool mousePressed = false;
    bool mouseReleased = false;

    bool middleMousePressed = false;
    bool middleMouseReleased = false;
    bool middleMouseDown = false;
    float scrollDelta = 0.0f;

    bool rotationE = false;
    bool rotationQ = false;

    bool toggleUI = false;

    Vec2 mouseWorldPos;
};

struct BodyForCreate {
    float mass = 10.0f;
    float color[3] = {1, 1, 1};
    float radius = 40.0f;
    float height = 40.0f;
    float width = 60.0f;
    float restitution = 0.5f;
    float friction = 0.5f;
    float angle = 0.0f;
    Shape shape = CircleShape(radius);
};

class Renderer {
   public:
    Renderer(unsigned int width, unsigned int height, const std::string &title,
             unsigned int fpsLimit);
    ~Renderer();
    bool isOpen();
    Input pollEvent(const Tools &tools);
    void beginFrame(sf::Time elapsed);
    void drawCircle(Vec2 pos, float radius, sf::Color color,
                    bool highlighted = false);
    void drawBox(Vec2 pos, Vec2 halfExterns, sf::Color color, float angle,
                 bool highlighted = false);
    void endFrame();
    void drawLine(Vec2 from, Vec2 to, sf::Color color);
    void drawPoint(Vec2 pos, float radius, sf::Color color);
    void drawArrow(Vec2 start, Vec2 end, float headLen, sf::Color color);
    void drawSpring(Vec2 from, Vec2 to, sf::Color color);
    void drawGrid();
    Vec2 getMouseWorldPos();
    void drawImGuiPanel(bool &pause, bool &debugDraw, World &world, bool &grid,
                        float fixedDt, bool &record, double simTime, int recordedSteps,
                        Tools &tools);
    void drawStatPanel(float fps, int bodiesCount, int contactsCount, float K);
    bool isMouseInScene() const;
    Body GetBodyForCreate() const;
    Spring GetSpringForCreate() const;
    bool IsSelect() const;
    bool drawBodyInspector(Body *body);
    void rotE();
    void rotQ();
    Camera2D &getCamera();

    bool showUI = true;

   private:
    static constexpr float PANEL_WIDTH = 250.0f;
    static constexpr float INSPECTOR_WIDTH = 250.0f;
    static constexpr float STAT_PANEL_HEIGHT = 40.0f;

    Camera2D camera;
    sf::RenderWindow window;
    sf::Font font;
    BodyForCreate bodyForCreate;
    Spring springForCreate;
    bool selected = false;
    int shapeId = 0;
    char sceneNameSave[100] = {};
    char sceneNameLoad[100] = {};
    std::string errorMessage;
    float cellSize = 50.0f;
    float newColor[3] = {1, 1, 1};
    float highlightSize = 4.0f;

    sf::FloatRect getSceneRect() const;
    // void updateSceneView();
    void setupImGuiStyle();
};
