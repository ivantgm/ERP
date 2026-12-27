#pragma once

#include "FrameCadastro.h"
#include "PanelMenu.h"

// Grupos de usuarios, com as permissoes do menu que os usuarios herdam. O layout
// e "grupo_usuario"; aqui fica so o campo "menu", mostrado como uma arvore.
class FrameCadastroGrupoUsuario : public FrameCadastro
{
public:
    FrameCadastroGrupoUsuario(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoLer(Json& registro) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AoMudarModo(void) override;

private:
    PanelMenu* m_menu;
};
