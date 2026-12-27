#include "FrameJson.h"

FrameJson::FrameJson(wxWindow* parent, const wxString& titulo, const PanelJson::Json& dados,
    const PanelJson::Json& estrutura, FuncaoSalvar salvar, PanelJson::FuncoesLookup lookups)
    : FrameBasico(parent, wxID_ANY, titulo), salvar(std::move(salvar))
{
    wxPanel* fundo = new wxPanel(this);
    m_formulario = new PanelJson(fundo, titulo, dados, estrutura, lookups);

    if (estrutura.is_object()) {
        secao = wxString::FromUTF8(estrutura.value("ajuda", ""));
    }
    m_btnSalvar = new wxButton(fundo, wxID_SAVE, "&Salvar");
    m_btnSalvar->Disable();
    m_btnCancelar = new wxButton(fundo, wxID_CANCEL, "&Cancelar");
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(m_btnSalvar);
    botoes->Add(m_btnCancelar, 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_formulario, 1, wxEXPAND | wxALL, 6);
    principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    fundo->SetSizer(principal);

    m_formulario->AoAlterar([this] { m_btnSalvar->Enable(); });
    m_btnSalvar->Bind(wxEVT_BUTTON, &FrameJson::OnSalvar, this);
    m_btnCancelar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(true); }); // sem perguntar
    Bind(wxEVT_CLOSE_WINDOW, &FrameJson::OnFecharJanela, this);
    m_formulario->AjustarJanela(this, FromDIP(wxSize(50, 100)));
}

void FrameJson::TrazerParaFrente(void)
{
    if (IsIconized()) {
        Restore();
    }
    Raise();
}

void FrameJson::OnSalvar(wxCommandEvent& event)
{
    try {
        if (salvar(m_formulario->LerDados())) {
            Close(true);
        }
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameJson::OnFecharJanela(wxCloseEvent& event)
{
    if (event.CanVeto() && Alterado()) {
        TrazerParaFrente();
        if (wxMessageBox(L"Deseja fechar sem salvar as alterações?", L"Confirmação",
                wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
            event.Veto();
            return;
        }
    }
    event.Skip();
}
