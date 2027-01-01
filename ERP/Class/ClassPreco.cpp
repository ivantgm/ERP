#include "ClassPreco.h"
#include "ClassException.h"

Decimal ClassPreco::Venda(const Decimal& custo, const Decimal& markup)
{
    return (custo * (Decimal(100) + markup) / Decimal(100)).Arredondar(2);
}

Decimal ClassPreco::Markup(const Decimal& custo, const Decimal& venda)
{
    return ((venda - custo) * Decimal(100) / custo).Arredondar(4);
}

// Vazio e zero sao diferentes: sem preco nao e o mesmo que de graca.
static bool Iguais(const wxString& um, const wxString& outro)
{
    Decimal a, b;
    const bool tem_a = Decimal::Ler(um, a), tem_b = Decimal::Ler(outro, b);
    return tem_a == tem_b && a == b;
}

wxString ClassPreco::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

void ClassPreco::Registrar(const wxString& produto, const wxString& compra)
{
    const wxString id = database.Escapar(produto);
    const DataSet atual = database.Execute("SELECT preco_custo, markup, preco_venda FROM produto WHERE id = " + id);
    if (atual.linhas.empty()) {
        throw ERPException(wxString::Format(L"O produto %s não existe.", produto));
    }
    const DataSet ultima = database.Execute("SELECT preco_custo, markup, preco_venda FROM produto_preco_historico WHERE u_delete IS NULL AND id_produto = " +
        id + " ORDER BY id DESC LIMIT 1");
    bool mudou = ultima.linhas.empty() || !compra.empty();
    for (size_t i = 0; i < 3 && !mudou; i++) {
        mudou = !Iguais(atual.linhas[0][i], ultima.linhas[0][i]);
    }
    if (!mudou) {
        return;
    }
    database.Execute("INSERT INTO produto_preco_historico(id_produto, preco_custo, markup, preco_venda, origem, id_compra, u_insert, ts_insert) "
        "SELECT id, preco_custo, markup, preco_venda, " + (compra.empty() ? wxString("'C', NULL") : "'E', " + database.Escapar(compra)) + ", " + SqlUsuario() + ", " +
        database.SqlAgora() + " FROM produto WHERE id = " + id);
}

bool ClassPreco::Desfazer(const wxString& produto, const wxString& compra)
{
    const wxString id = database.Escapar(produto), da_compra = "u_delete IS NULL AND id_produto = " + id + " AND id_compra = " + database.Escapar(compra);
    const wxString ultima = "SELECT id_compra, preco_custo, markup, preco_venda FROM produto_preco_historico WHERE u_delete IS NULL AND id_produto = " + id +
        " ORDER BY id DESC LIMIT 1";
    const DataSet antes = database.Execute(ultima);
    database.Execute("UPDATE produto_preco_historico SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE " + da_compra);
    if (antes.linhas.empty() || antes.linhas[0][0] != compra) {
        return false;
    }
    const DataSet anterior = database.Execute(ultima);
    if (!anterior.linhas.empty()) {
        const auto valor = [&](size_t coluna) { return anterior.linhas[0][coluna].empty() ? wxString("NULL") : anterior.linhas[0][coluna]; };
        database.Execute("UPDATE produto SET preco_custo = " + valor(1) + ", markup = " + valor(2) + ", preco_venda = " + valor(3) + ", u_edit = " +
            SqlUsuario() + ", ts_edit = " + database.SqlAgora() + " WHERE id = " + id);
    }
    return true;
}

DataSet ClassPreco::Historico(const wxString& produto) const
{
    return database.Execute("SELECT h.ts_insert, h.preco_custo, h.markup, h.preco_venda, h.origem, h.id_compra, u.nome AS usuario "
        "FROM produto_preco_historico h LEFT JOIN usuario u ON u.id = h.u_insert WHERE h.u_delete IS NULL AND h.id_produto = " +
        database.Escapar(produto) + " ORDER BY h.id DESC");
}
