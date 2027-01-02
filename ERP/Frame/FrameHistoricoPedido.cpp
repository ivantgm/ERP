#include "FrameHistoricoPedido.h"
#include "ClassRegistro.h"
#include "FrameAnexosPedido.h"

FrameHistoricoPedido::FrameHistoricoPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id)
    : FrameBasico(parent, wxID_ANY, L"Histórico do pedido de compra " + id, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    controle(*database)
{
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(1000, 280)));
    m_grid->SetNomeArquivo(GetTitle());
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    m_grid->AdicionarBotao("&Abrir o PDF enviado", wxART_FILE_OPEN, [this] { AbrirPDF(); }, Grid::Painel::EmCima);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);
    m_grid->SetDados(controle.Historico(id));
    if (m_grid->GetNumberRows() > 0) {
        m_grid->Marcar(0);
    }
    CentreOnParent();
    m_grid->SetFocus();
}

void FrameHistoricoPedido::AbrirPDF(void)
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= m_grid->GetNumberRows()) {
        throw ERPException(L"Este pedido ainda não foi enviado.");
    }
    const wxString evento = m_grid->GetCellValue(linha, 0);
    FrameAnexosPedido::AbrirCopia(controle.LerEnviado(evento), "erp-pedido-" + evento);
}
