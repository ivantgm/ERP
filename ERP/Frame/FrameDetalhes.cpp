#include "FrameDetalhes.h"

FrameDetalhes::FrameDetalhes(wxWindow* parent, const wxString& titulo, const PanelJson::Json& dados, const PanelJson::Json& estrutura, const wxString& registro)
    : FrameBasico(parent, wxID_ANY, titulo, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX)
{
    PanelJson::FuncoesLookup lookups; // a empresa aparece como nos cadastros, mas nada pode ser escolhido
    lookups.ler = [](const PanelJson::Json&, const std::string&, const wxString&) { return PanelJson::Json(); };
    lookups.pesquisar = [](wxWindow*, const PanelJson::Json&, const wxString&, bool, PanelJson::Json&) { return false; };
    lookups.cadastrar = [](wxWindow*, const PanelJson::Json&, PanelJson::Json&) { return false; };
    PanelJson* formulario = new PanelJson(this, titulo, dados, estrutura, lookups);
    formulario->SetRegistro(registro);
    formulario->PermitirEdicao(false);
    wxButton* fechar = new wxButton(this, wxID_CANCEL, "&Fechar");
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(fechar);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(formulario, 1, wxEXPAND);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizer(principal);
    formulario->AjustarJanela(this, FromDIP(wxSize(40, 100)));
    fechar->SetFocus();
}
