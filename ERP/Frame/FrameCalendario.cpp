#include "FrameCalendario.h"
#include <wx/display.h>
#include <algorithm>

FrameCalendario::FrameCalendario(wxWindow* campo, const wxDateTime& data)
    : FrameBasico(wxGetTopLevelParent(campo), wxID_ANY, L"Calendário")
{
    m_calendario = new wxCalendarCtrl(this, wxID_ANY, data);
    wxButton* m_btnOk = new wxButton(this, wxID_OK, "&Selecionar");
    wxButton* m_btnCancelar = new wxButton(this, wxID_CANCEL, "&Cancelar");
    m_btnOk->SetDefault();

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(m_btnOk);
    botoes->Add(m_btnCancelar, 0, wxLEFT, 8);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_calendario, 1, wxEXPAND | wxALL, 8);
    principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    SetSizerAndFit(principal);
    Posicionar(campo);

    m_calendario->Bind(wxEVT_CALENDAR_DOUBLECLICKED, [this](wxCalendarEvent&) { EndModal(wxID_OK); });
    m_calendario->SetFocus();
}

// Embaixo do campo; se nao couber na tela, em cima.
void FrameCalendario::Posicionar(const wxWindow* campo)
{
    const wxRect tela = wxDisplay(campo).GetClientArea();
    const wxRect alvo = campo->GetScreenRect();
    const wxSize tamanho = GetSize();
    wxPoint posicao(alvo.x, alvo.GetBottom() + FromDIP(2));
    if (posicao.y + tamanho.y > tela.GetBottom()) {
        posicao.y = alvo.y - tamanho.y - FromDIP(2);
    }
    posicao.x = std::max(tela.x, std::min(posicao.x, tela.GetRight() - tamanho.x));
    posicao.y = std::max(tela.y, posicao.y);
    SetPosition(posicao);
}
