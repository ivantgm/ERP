#include "BalaoAjuda.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/display.h>
#include <algorithm>

static const int INTERVALO = 100; // milissegundos

wxWeakRef<BalaoAjuda> BalaoAjuda::aberto;

BalaoAjuda::BalaoAjuda(wxWindow* janela, const wxString& titulo, const wxString& texto, const wxString& secao)
    : wxFrame(wxGetTopLevelParent(janela), wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
        wxFRAME_NO_TASKBAR | wxFRAME_FLOAT_ON_PARENT | wxBORDER_SIMPLE),
    secao(secao), foco(FindFocus()), relogio(this),
    resta(8000 + 60 * static_cast<int>(texto.length())) // tempo para ler
{
    SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_INFOBK));
    SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_INFOTEXT));
    wxStaticText* m_lblTitulo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblTitulo->SetLabelText(titulo);
    m_lblTitulo->SetFont(m_lblTitulo->GetFont().Bold());
    wxStaticText* m_lblTexto = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblTexto->SetLabelText(texto);
    m_lblTexto->Wrap(FromDIP(420));

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_lblTitulo, 0, wxALL, 10);
    principal->Add(m_lblTexto, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
    if (!secao.empty()) {
        wxButton* m_btnMais = new wxButton(this, wxID_ANY, "Mais ajuda (F1)");
        m_btnMais->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { MaisAjuda(); });
        principal->Add(m_btnMais, 0, wxALIGN_RIGHT | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    }
    SetSizerAndFit(principal);
    Posicionar(janela);
    Bind(wxEVT_TIMER, &BalaoAjuda::OnRelogio, this);
    relogio.Start(INTERVALO);
}

// Embaixo do campo; se nao couber na tela, em cima.
void BalaoAjuda::Posicionar(const wxWindow* janela)
{
    const wxRect tela = wxDisplay(janela).GetClientArea();
    const wxSize tamanho = GetSize();
    wxRect alvo = janela->GetScreenRect();
    wxPoint posicao(alvo.x, alvo.GetBottom() + FromDIP(4));
    if (janela->IsTopLevel()) {
        posicao = janela->ClientToScreen(wxPoint((janela->GetClientSize().x - tamanho.x) / 2, FromDIP(12)));
    }
    else if (posicao.y + tamanho.y > tela.GetBottom()) {
        posicao.y = alvo.y - tamanho.y - FromDIP(4);
    }
    posicao.x = std::max(tela.x, std::min(posicao.x, tela.GetRight() - tamanho.x));
    posicao.y = std::max(tela.y, std::min(posicao.y, tela.GetBottom() - tamanho.y));
    SetPosition(posicao);
}

void BalaoAjuda::Mostrar(wxWindow* janela, const wxString& titulo, const wxString& texto, const wxString& secao)
{
    if (aberto && aberto->foco.get() == FindFocus() && !aberto->secao.empty()) {
        aberto->MaisAjuda();
        return;
    }
    Fechar();
    aberto = new BalaoAjuda(janela, titulo, texto, secao);
    aberto->ShowWithoutActivating();
}

void BalaoAjuda::MostrarDaTela(wxWindow* tela, const wxString& secao)
{
    Mostrar(tela, wxGetTopLevelParent(tela)->GetLabel(), L"Veja no manual como usar esta tela.", secao);
}

bool BalaoAjuda::Fechar(void)
{
    if (!aberto) {
        return false;
    }
    aberto->relogio.Stop();
    aberto->Destroy(); // so some de verdade depois deste evento
    aberto = nullptr;
    return true;
}

void BalaoAjuda::OnRelogio(wxTimerEvent& event)
{
    const wxWindow* atual = FindFocus();
    const wxMouseState mouse = wxGetMouseState();
    const bool em_cima = GetScreenRect().Contains(mouse.GetPosition());
    const bool no_balao = atual == this || (atual && wxGetTopLevelParent(const_cast<wxWindow*>(atual)) == this);
    resta -= em_cima ? 0 : INTERVALO;
    if ((atual != foco.get() && !no_balao) || (mouse.LeftIsDown() && !em_cima) || resta <= 0) {
        Fechar();
    }
}

void BalaoAjuda::MaisAjuda(void)
{
    wxWindow* pai = GetParent();
    const wxString qual = secao;
    Fechar();
    try {
        AbrirManual(qual);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, pai);
    }
}
