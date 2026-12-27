#pragma once

#include "BalaoAjuda.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/wx.h>
#include <string>
#include <typeinfo>
#include <utility>

// Base de todas as telas, com o que elas tem em comum. TJanela e o tipo de
// janela do wxWidgets: FrameBasico<wxFrame> ou FrameBasico<wxDialog>.
//
// Os botoes usam "&" antes da letra do atalho (Alt+letra), sem repetir a letra na
// mesma tela. O wxWidgets faz o mesmo no Linux.
//
// F1 oferece a secao do manual que fala da tela: a ancora com o nome da classe. Sem
// ela, o manual abre no comeco. Nos formularios, o PanelJson mostra antes o hint do
// campo.
// Shift+F1 copia o nome da classe da tela aberta (ex.: FrameLogin).
template<class TJanela>
class FrameBasico : public TJanela, public TelaComAjuda
{
public:
    template<class... Args>
    explicit FrameBasico(Args&&... args) : TJanela(std::forward<Args>(args)...)
    {
        // CHAR_HOOK chega aqui antes do controle que esta com o foco.
        this->Bind(wxEVT_CHAR_HOOK, &FrameBasico::OnTecla, this);
        this->Bind(wxEVT_SHOW, [this](wxShowEvent& event) {
            event.Skip();
            if (event.IsShown()) {
                SublinharAtalhos(this);
            }
        });
    }

    wxString NomeClasse(void) const
    {
        // Visual C++: "class FrameLogin"; GCC: "10FrameLogin".
        const std::string nome = typeid(*this).name();
        return nome.substr(nome.find_first_not_of("0123456789", nome.rfind(' ') + 1));
    }

    wxString SecaoAjuda(void) const override { return NomeClasse(); }

protected:
    // Botao que o Esc aciona, se a tela quiser. Os dialogos ja fazem isso sozinhos.
    virtual wxButton* BotaoEsc(void) const { return nullptr; }

private:
    static void Clicar(wxButton* botao)
    {
        wxCommandEvent clique(wxEVT_BUTTON, botao->GetId());
        clique.SetEventObject(botao);
        wxPostEvent(botao, clique);
    }

    // Botao visivel e habilitado com este atalho, em qualquer painel da tela.
    static wxButton* BotaoDoAtalho(const wxWindow* pai, wxChar letra)
    {
        for (wxWindow* janela : pai->GetChildren()) {
            if (janela->IsTopLevel() || !janela->IsShown() || !janela->IsThisEnabled()) {
                continue;
            }
            wxButton* botao = wxDynamicCast(janela, wxButton);
            if (botao && wxString(letra).IsSameAs(botao->GetLabel().AfterFirst('&').Left(1), false)) {
                return botao;
            }
            if (wxButton* dentro = BotaoDoAtalho(janela, letra)) {
                return dentro;
            }
        }
        return nullptr;
    }

    void OnTecla(wxKeyEvent& event)
    {
        // O Windows so procura o atalho no painel que esta com o foco.
        const int tecla = event.GetKeyCode();
        if (event.GetModifiers() == wxMOD_ALT && tecla > ' ' && tecla < 127) {
            if (wxButton* botao = BotaoDoAtalho(this, static_cast<wxChar>(tecla))) {
                Clicar(botao);
                return;
            }
        }
        if (tecla == WXK_ESCAPE && BalaoAjuda::Fechar()) {
            return;
        }
        // Tecla segurada nao conta, para cancelar e fechar nao acontecerem de uma vez.
        wxButton* esc = tecla == WXK_ESCAPE && event.GetModifiers() == wxMOD_NONE ? BotaoEsc() : nullptr;
        const wxWindow* foco = wxWindow::FindFocus();
        if (esc && esc->IsEnabled() && !event.IsAutoRepeat() && !ListaAberta(foco) &&
            (!foco || wxGetTopLevelParent(const_cast<wxWindow*>(foco)) == this)) {
            Clicar(esc);
            return;
        }
        if (tecla == WXK_F1 && event.GetModifiers() == wxMOD_NONE) {
            BalaoAjuda::MostrarDaTela(this, SecaoAjuda());
            return;
        }
        if (event.GetKeyCode() != WXK_F1 || event.GetModifiers() != wxMOD_SHIFT) {
            event.Skip();
            return;
        }
        try {
            CopiarTexto(NomeClasse());
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    }
};
