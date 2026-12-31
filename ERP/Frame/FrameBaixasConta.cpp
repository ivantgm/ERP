#include "FrameBaixasConta.h"
#include "ClassRegistro.h"
#include "ClassUsuario.h"

FrameBaixasConta::FrameBaixasConta(wxWindow* parent, std::shared_ptr<ClassDatabase> database, bool pagar, const wxString& id)
    : FrameBasico(parent, wxID_ANY, (pagar ? "Pagamentos da conta " : "Recebimentos da conta ") + id, wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    database(database), financeiro(*database), id(id)
{
    if (financeiro.Pagamentos(id).linhas.empty()) {
        throw ERPException(pagar ? L"Esta conta ainda não tem nenhum pagamento." : L"Esta conta ainda não tem nenhum recebimento.");
    }
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(860, 220)));
    m_grid->SetNomeArquivo(GetTitle());
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    wxButton* estornar = m_grid->AdicionarBotao("&Estornar", wxART_UNDO, [this] { Estornar(); }, Grid::Painel::EmCima);
    if (!ClassUsuario(*database).Pode("estornar_baixa")) {
        estornar->Disable();
        estornar->SetToolTip(L"Seu usuário não tem a permissão para estornar.");
    }
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);
    Mostrar();
    CentreOnParent();
    m_grid->SetFocus();
}

void FrameBaixasConta::Mostrar(void)
{
    m_grid->SetDados(financeiro.Pagamentos(id));
    if (m_grid->GetNumberRows() > 0) {
        m_grid->Marcar(0);
    }
}

void FrameBaixasConta::Estornar(void)
{
    std::vector<wxString> ids;
    for (const int linha : m_grid->LinhasEscolhidas()) {
        ids.push_back(m_grid->GetCellValue(linha, 0));
    }
    if (ids.empty()) {
        throw ERPException(L"Escolha antes a linha que vai ser estornada.");
    }
    const wxString quais = ids.size() == 1 ? wxString(L"o lançamento da linha escolhida") :
        wxString::Format(L"os %d lançamentos escolhidos", static_cast<int>(ids.size()));
    if (wxMessageBox(wxString::Format(L"Deseja estornar %s?\n\nO valor volta a ficar em aberto, e os juros, o desconto e a tarifa são excluídos.", quais),
        L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    financeiro.Estornar(ids);
    estornou = true;
    Mostrar();
    if (m_grid->GetNumberRows() == 0) {
        EndModal(wxID_CANCEL);
    }
}
