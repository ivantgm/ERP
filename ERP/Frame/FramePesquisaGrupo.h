#pragma once

#include "FramePesquisa.h"

// Pesquisa de grupos dos cadastros.
class FramePesquisaGrupo : public FramePesquisa
{
public:
    FramePesquisaGrupo(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "grupo", database) {}
};
