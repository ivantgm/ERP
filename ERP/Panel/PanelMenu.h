#pragma once

#include "ClassMenu.h"
#include <wx/wx.h>
#include <wx/treectrl.h>
#include <map>

// Permissoes do menu do sistema (ver ClassMenu): a arvore do menu a esquerda e,
// a direita, as opcoes do item selecionado. No grupo, da para mudar todas; no
// usuario, so as que o grupo permite, e o menu vem de ClassMenu::Herdar(). O botao
// direito na arvore muda todas de uma vez.
class PanelMenu : public wxPanel
{
public:
    using Json = ClassMenu::Json;

    enum class Uso { Grupo, Usuario };

    PanelMenu(wxWindow* parent, Uso uso);
    ~PanelMenu(void) override;

    // O item selecionado continua o mesmo ao trocar as permissoes.
    void SetMenu(const Json& menu);
    const Json& GetMenu(void) const { return menu; }

    // Bloqueado, ainda da para navegar pela arvore. O painel nasce bloqueado.
    void PermitirEdicao(bool permitir);

    // Texto acima da arvore; vazio esconde.
    void SetObservacao(const wxString& texto);

private:
    const Uso uso;
    Json menu;
    std::map<void*, Json*> nos; // item da arvore -> item dentro de "menu"
    bool edicao = false;
    wxStaticText* m_lblObservacao;
    wxTreeCtrl* m_arvore;
    wxStaticText* m_lblItem;
    wxCheckBox* m_habilitado;
    wxCheckBox* m_modificavel;
    wxStaticText* m_lblAviso;

    void Incluir(const wxTreeItemId& pai, Json& itens);
    // Refaz os textos da arvore, que mostram o que nao esta liberado.
    void AtualizarArvore(const wxTreeItemId& pai, bool pai_habilitado);
    Json* Selecionado(void) const;
    void MostrarOpcoes(void);
    void OnOpcao(const char* atributo, bool valor);
    bool PodeHabilitar(const Json& item) const { return uso == Uso::Grupo || item.value("modificavel", false); }
    void Habilitar(Json& item, bool valor); // sem refazer a tela
    void DesabilitarTudo(Json& itens);
    // O item que estava liberado deixa de estar, e o que nao estava passa a estar. O menu fica
    // habilitado se sobrar algum item liberado nele. Devolve se sobrou.
    bool Inverter(Json& itens, bool pai_habilitado);
    void OnMenuArvore(wxContextMenuEvent& event);
};
