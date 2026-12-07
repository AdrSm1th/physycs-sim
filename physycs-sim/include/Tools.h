#pragma once

enum Tool { CREATE, MOVE, SPRING };

struct Tools {
    void pick(Tool tool);
    bool getCreate() const;
    bool getMove() const;
    bool getSpring() const;

   private:
    bool create = false;
    bool move = false;
    bool spring = false;
};