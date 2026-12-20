#pragma once

#include "SFML/Graphics.hpp"

class Camera2D {
   public:
    Camera2D();

    void move(const sf::Vector2<float>& offset);
    void zoomAt(float scrollDelta);
    void setViewport(const sf::FloatRect& rect, sf::Vector2u windowSize);
    void resize(const sf::FloatRect& rect);
    void reset();
    const sf::View& getView() const;

   private:
    sf::View sceneView;
    float zoom = 1.0f;
    sf::Vector2f baseSize{1280.f, 720.f};
    sf::Vector2f initialCenter{640.f, 360.f};

    float MIN_ZOOM = 0.1f;
    float MAX_ZOOM = 10.0f;

    void updateViewSize();
};