#include "FrameTexto.h"

FrameTexto::FrameTexto(wxWindow* parent, const wxString& titulo, const wxString& explicacao, const wxString& texto, const wxString& botao, size_t minimo,
    size_t maximo, const Acao& acao)
    : FrameBasico(parent, wxID_ANY, titulo, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), minimo(minimo), maximo(maximo),
    acao(acao)
{
    wxStaticText* explica = new wxStaticText(this, wxID_ANY, explicacao);
    explica->Wrap(FromDIP(560));
    m_txtTexto = new wxTextCtrl(this, wxID_ANY, texto, wxDefaultPosition, FromDIP(wxSize(560, maximo > 300 ? 180 : 90)), wxTE_MULTILINE);
    m_lblTamanho = new wxStaticText(this, wxID_ANY, wxEmptyString);
    wxButton* confirmar = new wxButton(this, wxID_OK, botao);
    wxButton* voltar = new wxButton(this, wxID_CANCEL, "&Voltar");

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_lblTamanho, 1, wxALIGN_CENTRE_VERTICAL);
    botoes->Add(confirmar, 0, wxRIGHT, 8);
    botoes->Add(voltar);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(explica, 0, wxALL, 12);
    principal->Add(m_txtTexto, 1, wxEXPAND | wxLEFT | wxRIGHT, 12);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);
    SetSizerAndFit(principal);
    CentreOnParent();

    m_txtTexto->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MostrarTamanho(); });
    confirmar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Confirmar(); });
    MostrarTamanho();
    m_txtTexto->SetFocus();
    m_txtTexto->SetInsertionPointEnd();
}

void FrameTexto::MostrarTamanho(void)
{
    m_lblTamanho->SetLabel(wxString::Format("%zu letras, de %zu a %zu", m_txtTexto->GetValue().Strip(wxString::both).length(), minimo, maximo));
}

void FrameTexto::Confirmar(void)
{
    try {
        if (acao(this, m_txtTexto->GetValue())) {
            EndModal(wxID_OK);
        }
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        m_txtTexto->SetFocus();
    }
}
