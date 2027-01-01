#include "FramePesquisaConferencia.h"
#include "FrameConferirCompra.h"
#include "Util.h"
#include <wx/tokenzr.h>

FramePesquisaConferencia::FramePesquisaConferencia(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "compra", database)
{
    SetTitle(L"Conferência de compras");
    SetRotuloEscolher("Con&ferir");
    SetSize(FromDIP(wxSize(900, 480)));
    CentreOnParent();
}

std::vector<DataSet::Coluna> FramePesquisaConferencia::Colunas(void) const
{
    return { { "id", true, "Compra" }, { "numero", true, "Nota" }, { "fornecedor", false, "Fornecedor" }, { "empresa", false, "Empresa" },
        { "data_entrada", false, "Entrada" }, { "ts_liberacao", false, "Liberada em" }, { "leituras", true, "Leituras" } };
}

bool FramePesquisaConferencia::TemRegistros(void)
{
    if (Database()->Execute("SELECT 1 FROM compra WHERE u_delete IS NULL AND situacao = 'C' LIMIT 1").linhas.empty()) {
        throw ERPException(L"Nenhuma compra está esperando a conferência.\n\nPara uma aparecer aqui, use o botão Liberar para conferência, na tela Entrada de compra.");
    }
    return true;
}

wxString FramePesquisaConferencia::ProcurarExcluido(const wxString& texto)
{
    return texto.empty() ? L"Nenhuma compra está esperando a conferência." : L"Nenhuma compra em conferência tem este texto.";
}

DataSet FramePesquisaConferencia::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem)
{
    wxString filtro, ordenar;
    for (const wxString& palavra : wxStringTokenize(SemAcentos(texto))) {
        wxString condicao;
        for (const DataSet::Coluna& coluna : Colunas()) {
            const wxString procurada = coluna.nome == "data_entrada" || coluna.nome == "ts_liberacao" ? DateTextCtrl::TextoParaBusca(palavra) : palavra;
            condicao += (condicao.empty() ? "" : " OR ") + Database()->SqlSemAcentos("r." + coluna.nome) + " LIKE " +
                Database()->Escapar("%" + EscaparLike(procurada) + "%") + " ESCAPE '!'";
        }
        filtro += (filtro.empty() ? " WHERE (" : " AND (") + condicao + ")";
    }
    for (const OrdemCampo& campo : ordem) {
        for (const DataSet::Coluna& coluna : Colunas()) {
            if (coluna.nome == campo.coluna) {
                ordenar += (coluna.numerica ? "r." + coluna.nome : Database()->SqlSemAcentos("r." + coluna.nome)) + (campo.decrescente ? " DESC, " : ", ");
            }
        }
    }
    DataSet dados = Database()->Execute("SELECT r.* FROM (SELECT c.id, c.numero, f.nome AS fornecedor, e.nome AS empresa, c.data_entrada, c.ts_liberacao, "
        "(SELECT COUNT(*) FROM compra_conferencia l WHERE l.ts_delete IS NULL AND l.id_compra = c.id) AS leituras FROM compra c JOIN pessoa f ON f.id = c.id_fornecedor "
        "JOIN pessoa e ON e.id = c.id_empresa WHERE c.u_delete IS NULL AND c.situacao = 'C') r" + filtro + " ORDER BY " + ordenar + "r.id" +
        wxString::Format(" LIMIT %d OFFSET %d", quantidade, pular));
    for (auto& linha : dados.linhas) {
        for (const size_t data : { size_t(4), size_t(5) }) {
            wxDateTime dia;
            if (dia.ParseISODate(linha[data].Left(10))) {
                linha[data] = DateTextCtrl::DataParaTexto(dia) + linha[data].Mid(10, 6);
            }
        }
    }
    return dados;
}

void FramePesquisaConferencia::Escolher(void)
{
    const int linha = LinhaAtual();
    if (linha < 0) {
        return;
    }
    try {
        FrameConferirCompra(this, Database(), Celula(linha, "id")).ShowModal();
        Atualizar();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        Atualizar();
    }
}
