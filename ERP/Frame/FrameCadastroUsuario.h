#pragma once

#include "ClassUsuario.h"
#include "FrameCadastro.h"
#include "PanelMenu.h"

// Usuarios. O layout e "usuario"; aqui ficam o campo "menu", com as permissoes
// herdadas do grupo, e as regras para o sistema nao ficar sem administrador.
class FrameCadastroUsuario : public FrameCadastro
{
public:
    // atual e quem esta usando o ERP: so um administrador mexe em outro.
    FrameCadastroUsuario(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const Usuario& atual);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoLer(Json& registro) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;
    void AoMudarModo(void) override;

private:
    const Usuario atual;
    wxString grupo; // o que esta escolhido no formulario; vazio se nenhum
    bool trocando = false;
    PanelMenu* m_menu;

    void OnAlterar(void);
    void TrocarGrupo(void);
    void MostrarObservacao(void);
};
