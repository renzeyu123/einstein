#pragma once
#include "raylib.h"

namespace einstein::ui {
class BoardArt {
public:
    enum Surface { Base, Tile, Piece };
    BoardArt();
    ~BoardArt();
    BoardArt(const BoardArt&)=delete;
    BoardArt& operator=(const BoardArt&)=delete;
    void light(Vector3 view) const;
    void tile(Vector3 center,::Color color,const Vector3* pieces,int count) const;
    void draw(Surface surface,Vector3 center,::Color color,float scale=1) const;
    void digit(Font font,int value,Vector3 center,Vector3 right,float height,::Color color) const;
private:
    Mesh meshes_[3];
    Material material_;
    int surface_,view_,pieces_,count_;
};
}
