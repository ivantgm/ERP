#include "FrameRemanejamento.h"
#include "ClassRegistro.h"
#include "ClassUsuario.h"

FrameRemanejamento::FrameRemanejamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id)
    : FrameBasico(parent, wxID_ANY, "Remanejamento da conta " + id, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    remanejamento(*database), primeira(remanejamento.Origem(id))
{
    if (primeira.empty()) {
        throw ERPException(L"Esta conta não veio de um remanejamento.");
    }
    const DataSet contas = remanejamento.Contas(primeira);
    antiga = contas.linhas.at(0)[1];
    Grid* grid = new Grid(this);
    grid->SetMinSize(FromDIP(wxSize(820, 260)));
    grid->SetNomeArquivo(GetTitle());
    grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    grid->SetDados(contas);
    grid->Marcar(0);
    wxButton* desfazer = grid->AdicionarBotao("&Desfazer o remanejamento...", wxART_UNDO, [this] { Desfazer(); }, Grid::Painel::EmCima);
    if (!ClassUsuario(*database).Pode("remanejar_contas")) {
        desfazer->Disable();
        desfazer->SetToolTip(L"Seu usuário não tem a permissão para remanejar contas.");
    }
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);
    CentreOnParent();
    grid->SetFocus();
}

void FrameRemanejamento::Desfazer(void)
{
    if (wxMessageBox(L"Deseja desfazer este remanejamento?\n\nAs contas novas são excluídas, e as antigas voltam a ficar em aberto.", L"Confirmação",
        wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    remanejamento.Desfazer(primeira);
    desfez = true;
    EndModal(wxID_CANCEL);
}
