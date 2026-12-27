#pragma once

#include "FramePesquisa.h"

// Pesquisa de usuarios.
class FramePesquisaUsuario : public FramePesquisa
{
public:
    FramePesquisaUsuario(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "usuario", database) {}
};
