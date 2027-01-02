#include "FramePesquisaPedidoCompra.h"
#include "LookupChoice.h"

// Na ordem da lista; vazio = todas. Mais de uma letra, qualquer uma delas.
static const std::vector<std::pair<const wchar_t*, const char*>> SITUACOES = { { L"Todas", "" }, { L"Em aberto", "DEP" }, { L"Em digitação", "D" },
    { L"Enviados", "E" }, { L"Recebidos em parte", "P" }, { L"Recebidos", "R" }, { L"Cancelados", "C" } };

FramePesquisaPedidoCompra::FramePesquisaPedidoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "pedido_compra", database)
{
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, L"Situação:"));
    m_choSituacao = new wxChoice(this, wxID_ANY);
    for (const auto& situacao : SITUACOES) {
        m_choSituacao->Append(situacao.first);
    }
    m_choSituacao->SetSelection(0);
    AdicionarFiltro(m_choSituacao);
    m_choFornecedor = new LookupChoice(this, database, "fornecedor", "Todos os fornecedores", [this] { Repetir(); });
    AdicionarFiltro(m_choFornecedor);
    m_choProduto = new LookupChoice(this, database, "produto", "Todos os produtos", [this] { Repetir(); });
    AdicionarFiltro(m_choProduto);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, L"Período:"));
    m_choPeriodo = new wxChoice(this, wxID_ANY);
    m_choPeriodo->Append("Do pedido");
    m_choPeriodo->Append("Da entrega");
    m_choPeriodo->SetSelection(0);
    AdicionarFiltro(m_choPeriodo);
    AdicionarPeriodo();
    for (wxChoice* escolha : { m_choSituacao, m_choPeriodo }) {
        escolha->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Repetir(); });
    }
    SetSize(FromDIP(wxSize(1200, 560)));
    CentreOnParent();
}

std::vector<ClassCadastro::Filtrado> FramePesquisaPedidoCompra::Filtros(void) const
{
    const auto escapar = [this](const wxString& texto) { return Database()->Escapar(texto); };
    std::vector<ClassCadastro::Filtrado> filtros;
    wxString situacoes;
    for (const char* letra = SITUACOES.at(m_choSituacao->GetSelection()).second; *letra; letra++) {
        situacoes += (situacoes.empty() ? "" : ", ") + escapar(wxString(*letra));
    }
    if (!situacoes.empty()) {
        filtros.push_back({ "situacao", situacoes, "IN" });
    }
    if (!m_choFornecedor->Chave().empty()) {
        filtros.push_back({ "id_fornecedor", m_choFornecedor->Chave() });
    }
    if (!m_choProduto->Chave().empty()) {
        filtros.push_back({ "id", "SELECT i.id_pedido_compra FROM pedido_compra_item i WHERE i.u_delete IS NULL AND i.id_produto = " + escapar(m_choProduto->Chave()), "IN" });
    }
    const Periodo periodo = LerPeriodo();
    const bool entrega = m_choPeriodo->GetSelection() == 1;
    wxString entregas;
    for (const auto& ponta : { std::make_pair(periodo.de, wxString(">=")), std::make_pair(periodo.ate, wxString("<=")) }) {
        if (ponta.first.empty()) {
            continue;
        }
        if (entrega) {
            entregas += " AND COALESCE(i.data_entrega, p.data_entrega) " + ponta.second + " " + escapar(ponta.first);
        }
        else {
            filtros.push_back({ "data_pedido", ponta.first, ponta.second });
        }
    }
    if (!entregas.empty()) {
        filtros.push_back({ "id", "SELECT p.id FROM pedido_compra p LEFT JOIN pedido_compra_item i ON i.id_pedido_compra = p.id AND i.u_delete IS NULL WHERE p.u_delete IS NULL" +
            entregas, "IN" });
    }
    return filtros;
}

DataSet FramePesquisaPedidoCompra::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem)
{
    Cadastro().Filtrar(Filtros());
    return FramePesquisa::Buscar(texto, pular, quantidade, ordem);
}

wxString FramePesquisaPedidoCompra::ProcurarExcluido(const wxString& texto)
{
    return Filtros().empty() ? FramePesquisa::ProcurarExcluido(texto) :
        wxString(L"Nenhum pedido encontrado. Para procurar também nos outros, mude os filtros em cima da tabela.");
}
