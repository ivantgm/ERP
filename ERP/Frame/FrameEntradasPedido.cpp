#include "FrameEntradasPedido.h"
#include "ClassRegistro.h"

FrameEntradasPedido::FrameEntradasPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& pedido)
    : FrameBasico(parent, wxID_ANY, "Entradas do pedido de compra " + pedido, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX)
{
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(900, 260)));
    m_grid->SetNomeArquivo(GetTitle());
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    m_grid->AdicionarBotao("&Abrir a compra", wxART_FILE_OPEN, [this] { Abrir(); }, Grid::Painel::EmCima);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(new wxStaticText(this, wxID_ANY, L"As quantidades estão na unidade do produto. Só a compra efetivada conta como recebida."), 1, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 12);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);
    m_grid->SetDados(ClassRecebimentoPedido(*database).Entradas(pedido));
    if (m_grid->GetNumberRows() > 0) {
        m_grid->Marcar(0);
    }
    CentreOnParent();
    m_grid->SetFocus();
}

void FrameEntradasPedido::Abrir(void)
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= m_grid->GetNumberRows()) {
        throw ERPException(L"Este pedido ainda não tem nenhuma entrada.");
    }
    compra = m_grid->GetCellValue(linha, 0);
    EndModal(wxID_OK);
}
