// Ассеты: текстуры и спрайты. PNG из assets/textures|sprites заменяют
// процедурные текстуры, если лежат на диске; иначе генерация на лету.
#pragma once
#include "render.h"
#include <map>

class AssetDB {
public:
    void init();                                   // генерация + загрузка PNG
    const Texture& tex(const char* name) const;    // текстура пола/стен (всегда есть)
    const Texture* sprite(const char* name) const; // PNG-спрайт или nullptr
private:
    std::map<std::string, Texture> textures;
    std::map<std::string, Texture> sprites;
    void loadOverrides();
};

extern AssetDB g_assets;
