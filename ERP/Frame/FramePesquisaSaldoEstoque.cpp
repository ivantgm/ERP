#include "FramePesquisaSaldoEstoque.h"
#include "ClassUsuario.h"
#include "DateTextCtrl.h"
#include "FrameCadastroMovimentoEstoque.h"
#include "FramePesquisaMovimentoEstoque.h"
#include "Util.h"
#include <wx/datetime.h>
#include <wx/tokenzr.h>

FramePesquisaSaldoEstoque::FramePesquisaSaldoEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "produto", database)
{
    SetTitle("Saldo do estoque");
    SetRotuloEscolher("&Ver movimentos");
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Mostrar por:"));
    m_choAgrupar = new wxChoice(this, wxID_ANY);
    for (const wxString& opcao : { wxString("Produto, local e lote"), wxString("Produto e local"), wxString("Produto") }) { // na ordem de Agrupar
        m_choAgrupar->Append(opcao);
    }
    m_choAgrupar->SetSelection(0);
    AdicionarFiltro(m_choAgrupar);
    m_chkZerados = new wxCheckBox(this, wxID_ANY, L"Mostrar também o que está &zerado");
    AdicionarFiltro(m_chkZerados);
    m_choAgrupar->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Repetir(); });
    m_chkZerados->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Repetir(); });
    SetSize(FromDIP(wxSize(1100, 540)));
    CentreOnParent();
}

ClassEstoque::Agrupar FramePesquisaSaldoEstoque::Agrupamento(void) const
{
    return static_cast<ClassEstoque::Agrupar>(m_choAgrupar->GetSelection());
}

std::vector<DataSet::Coluna> FramePesquisaSaldoEstoque::Colunas(void) const
{
    const ClassEstoque::Agrupar agrupar = Agrupamento();
    std::vector<DataSet::Coluna> colunas = { { "id", true, L"Código" }, { "sku", false, "SKU" }, { "nome", false, "Produto" }, { "un", false, "UN" } };
    if (agrupar != ClassEstoque::Agrupar::Produto) {
        colunas.push_back({ "local", false, "Local" });
    }
    if (agrupar == ClassEstoque::Agrupar::Lote) {
        colunas.push_back({ "lote", false, "Lote" });
        colunas.push_back({ "validade", false, "Validade" });
    }
    colunas.push_back({ "saldo", true, "Saldo" });
    colunas.push_back({ "disponivel", true, L"Sem os vencidos" });
    colunas.push_back({ "a_receber", true, "A receber" }); // dos pedidos de compra
    return colunas;
}

static bool Quantidade(const wxString& coluna)
{
    return coluna == "saldo" || coluna == "disponivel" || coluna == "a_receber";
}

bool FramePesquisaSaldoEstoque::TemRegistros(void)
{
    return !Database()->Execute("SELECT 1 FROM produto_estoque WHERE u_delete IS NULL LIMIT 1").linhas.empty() ||
        !Database()->Execute("SELECT 1 FROM pedido_compra WHERE u_delete IS NULL AND situacao IN ('E', 'P') LIMIT 1").linhas.empty();
}

wxString FramePesquisaSaldoEstoque::ProcurarExcluido(const wxString& texto)
{
    return m_chkZerados->GetValue() ? L"Nenhum saldo encontrado." :
        L"Nenhum saldo encontrado. Para ver também os produtos sem estoque, marque a opção em cima da tabela.";
}

DataSet FramePesquisaSaldoEstoque::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem)
{
    const std::vector<DataSet::Coluna> colunas = Colunas();
    wxString campos, filtro, ordenar;
    for (const DataSet::Coluna& coluna : colunas) {
        campos += (campos.empty() ? "" : ", ") + ("r." + coluna.nome);
    }
    for (const wxString& palavra : wxStringTokenize(SemAcentos(texto))) {
        wxString condicao;
        for (const DataSet::Coluna& coluna : colunas) {
            if (Quantidade(coluna.nome)) {
                continue;
            }
            const wxString procurada = coluna.nome == "validade" ? DateTextCtrl::TextoParaBusca(palavra) : palavra;
            condicao += (condicao.empty() ? "" : " OR ") + Database()->SqlSemAcentos("r." + coluna.nome) + " LIKE " +
                Database()->Escapar("%" + EscaparLike(procurada) + "%") + " ESCAPE '!'";
        }
        filtro += (filtro.empty() ? " WHERE (" : " AND (") + condicao + ")";
    }
    for (const OrdemCampo& campo : ordem) {
        for (const DataSet::Coluna& coluna : colunas) {
            if (coluna.nome == campo.coluna) {
                ordenar += (coluna.numerica ? "r." + coluna.nome : Database()->SqlSemAcentos("r." + coluna.nome)) + (campo.decrescente ? " DESC, " : ", ");
            }
        }
    }
    if (ordenar.empty()) {
        ordenar = Database()->SqlSemAcentos("r.nome") + ", r.id, ";
        if (Agrupamento() != ClassEstoque::Agrupar::Produto) {
            ordenar += Database()->SqlSemAcentos("r.local") + ", ";
        }
        if (Agrupamento() == ClassEstoque::Agrupar::Lote) {
            ordenar += "r.validade IS NULL, r.validade, ";
        }
    }
    DataSet dados = Database()->Execute("SELECT " + campos + " FROM (" + ClassEstoque(*Database()).SqlSaldos(Agrupamento(), m_chkZerados->GetValue()) +
        ") r" + filtro + " ORDER BY " + ordenar + "r.id, r.id_local, r.id_lote" + wxString::Format(" LIMIT %d OFFSET %d", quantidade, pular));
    for (auto& linha : dados.linhas) {
        for (size_t i = 0; i < colunas.size(); i++) {
            wxDateTime validade;
            double numero = 0;
            if (colunas[i].nome == "validade" && validade.ParseISODate(linha[i].Left(10))) {
                linha[i] = DateTextCtrl::DataParaTexto(validade);
            }
            else if (Quantidade(colunas[i].nome) && ClassEstoque::LerNumero(linha[i], numero)) {
                linha[i] = numero == 0 && colunas[i].nome == "a_receber" ? wxString() : ClassEstoque::Mostrar(numero);
            }
        }
    }
    return dados;
}

void FramePesquisaSaldoEstoque::Escolher(void)
{
    const int linha = LinhaAtual();
    if (linha < 0) {
        return;
    }
    try {
        const wxString id = Celula(linha, "id");
        const DataSet tipo = Database()->Execute("SELECT tipo FROM produto WHERE id = " + Database()->Escapar(id));
        if (!tipo.linhas.empty() && (tipo.linhas[0][0] == "K" || tipo.linhas[0][0] == "C")) {
            throw ERPException(wxString::Format(L"\"%s\" não tem movimentos próprios. O saldo mostra quantos dá para montar em cada local, com os "
                L"produtos que fazem parte dele.", Celula(linha, "nome")));
        }
        if (!ClassUsuario(*Database()).Pode("movimentos_estoque")) {
            throw ERPException(L"Seu usuário não tem acesso aos movimentos de estoque.");
        }
        FramePesquisaMovimentoEstoque pesquisa(this, Database());
        pesquisa.Filtrar({ "id_produto", id });
        if (pesquisa.ShowModalTodos() == wxID_OK) {
            (new FrameCadastroMovimentoEstoque(this, Database()))->ShowModal(pesquisa.Chave());
            Repetir();
        }
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
