#pragma once

#include "FramePesquisa.h"

// Pesquisa de grupos de usuarios.
class FramePesquisaGrupoUsuario : public FramePesquisa
{
public:
    FramePesquisaGrupoUsuario(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "grupo_usuario", database) {}
};
