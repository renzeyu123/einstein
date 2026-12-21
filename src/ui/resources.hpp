#pragma once
#include "raylib.h"

namespace einstein::ui {
    class Resources {

        public:
            Resources();
            ~Resources();
            Resources(const Resources&)=delete;
            Resources& operator=(const Resources&) =delete;

            const Font& font() const {
                return font_;
            }

            Shader posterInk() const { return posterInk_; }
            const Texture2D& dealer() const { return dealer_; }
            const Texture2D& arm() const { return arm_; }
            const Texture2D& menuType() const { return menuType_; }

            const Font& digits() const { return digits_; }
            const Font& latin() const { return latin_; }
            // Height and maximum width are in screen pixels.
            bool lettering(const char* text, Vector2 anchor, float height, float maxWidth,
                           float angle=0, bool centered=false, float opacity=1, ::Color tint={255,255,255,255}) const;

            bool posterText(const char* text,Vector2 anchor,float height,float maxWidth,float angle,
                            ::Color ink,bool centered=false,bool display=false) const;
            bool hasChinese() const {
                return hasChinese_;
            }

        private:
            Shader posterInk_{};
            Font font_{}, digits_{}, latin_{};
            Texture2D lettering_{},posterType_{};
            Texture2D menuType_{},dealer_{},arm_{};

            bool hasChinese_=false;
    };
}
