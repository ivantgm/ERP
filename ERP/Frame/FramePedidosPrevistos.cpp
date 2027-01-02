#include "FramePedidosPrevistos.h"
#include "ClassRegistro.h"
#include "ClassUsuario.h"
#include "DateTextCtrl.h"
#include "FrameCadastroPedidoCompra.h"
#include "Util.h"

FramePedidosPrevistos::FramePedidosPrevistos(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& titulo,
    const std::vector<ClassConsultaFinanceira::DoPedido>& pedidos)
    : FrameBasico(parent, wxID_ANY, titulo, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), database(database)
{
    DataSet dados;
    dados.colunas = { { "id", true, "Pedido" }, { "fornecedor", false, "Fornecedor" }, { "data", false, L"Previsão" }, { "valor", true, "Valor" } };
    Decimal total;
    for (const ClassConsultaFinanceira::DoPedido& pedido : pedidos) {
        dados.linhas.push_back({ pedido.pedido, pedido.fornecedor, DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(pedido.data)), FormatarNumero(pedido.valor.Texto(2), 2) });
        total += pedido.valor;
    }
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(680, 260)));
    m_grid->SetNomeArquivo("Pedidos de compra previstos");
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    m_grid->SetDados(dados);
    m_grid->Marcar(0);
    m_grid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this](wxGridEvent& event) {
        m_grid->Marcar(event.GetRow());
        Abrir();
    });
    wxStaticText* soma = new wxStaticText(this, wxID_ANY, "Total: " + FormatarNumero(total.Texto(2), 2));
    soma->SetFont(soma->GetFont().Bold());
    wxButton* abrir = new wxButton(this, wxID_ANY, "A&brir pedido...");
    abrir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Abrir(); });
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(soma, 1, wxALIGN_CENTER_VERTICAL);
    botoes->Add(abrir, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(new wxStaticText(this, wxID_ANY, L"O que falta receber de cada pedido, menos o adiantamento, no dia em que deve ser pago."), 0, wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);
    CentreOnParent();
    m_grid->SetFocus();
}

void FramePedidosPrevistos::Abrir(void)
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= m_grid->GetNumberRows()) {
        return;
    }
    try {
        if (!ClassUsuario(*database).Pode("pedido_compra")) {
            throw ERPException(L"Seu usuário não tem acesso aos pedidos de compra.");
        }
        (new FrameCadastroPedidoCompra(this, database))->ShowModal(m_grid->GetCellValue(linha, 0));
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
