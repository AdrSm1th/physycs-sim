#include "Tools.h"

void Tools::pick(Tool tool) {
    switch (tool) {
        case CREATE:
            create = true;
            move = false;
            spring = false;
            break;
        case MOVE:
            create = false;
            move = true;
            spring = false;
            break;
        case SPRING:
            create = false;
            move = false;
            spring = true;
            break;
        default:
            break;
    }
}

bool Tools::getCreate() const { return create; }
bool Tools::getMove() const { return move; }
bool Tools::getSpring() const { return spring; }