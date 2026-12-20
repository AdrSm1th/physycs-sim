#include "Camera2D.h"

#include "SFML/Graphics.hpp"
#include "Vec2.h"

Camera2D::Camera2D() {
    sceneView.setCenter(initialCenter);
}

void Camera2D::move(const sf::Vector2<float>& offset) {
    sceneView.move(offset);
}

void Camera2D::zoomAt(float scrollDelta) { 
    float factor = std::pow(0.9f, scrollDelta);

    zoom = std::clamp(zoom * factor, MIN_ZOOM, MAX_ZOOM);

    updateViewSize();
}

void Camera2D::setViewport(const sf::FloatRect& rect, sf::Vector2u windowSize){
    sceneView.setViewport(
        {{rect.position.x / windowSize.x,
          rect.position.y / windowSize.y},
         {rect.size.x / windowSize.x, rect.size.y / windowSize.y}});
}

void Camera2D::resize(const sf::FloatRect& rect) {
    baseSize = {rect.size.x * zoom, rect.size.y * zoom};
    sceneView.setSize(baseSize);
    updateViewSize();
}

void Camera2D::reset() {
    sceneView.setCenter(initialCenter);
    zoom = 1;

    updateViewSize();
}

const sf::View& Camera2D::getView() const { return sceneView; }

void Camera2D::updateViewSize() { sceneView.setSize(baseSize * zoom); }