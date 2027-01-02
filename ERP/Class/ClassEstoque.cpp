#include "ClassEstoque.h"
#include "ClassRecebimentoPedido.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <wx/datetime.h>

static const double TOLERANCIA = 0.000001; // as quantidades tem 3 casas

bool ClassEstoque::LerNumero(wxString texto, double& numero)
{
    texto.Replace(",", ".");
    return texto.ToCDouble(&numero);
}

wxString ClassEstoque::Mostrar(double quantidade)
{
    return FormatarNumero(FormatarNumero(wxString::FromCDouble(quantidade), 3), 0); // sem os zeros do fim
}

wxString ClassEstoque::SqlHoje(void) const
{
    return database.Escapar(wxDateTime::Today().FormatISODate());
}

wxString ClassEstoque::Nome(const wxString& tabela, const wxString& coluna, const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT " + coluna + " FROM " + tabela + " WHERE id = " + database.Escapar(id));
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

double ClassEstoque::Saldo(const Lugar& lugar) const
{
    const wxString& lote = std::get<2>(lugar);
    double saldo = 0;
    LerNumero(database.Execute("SELECT COALESCE(SUM(quantidade), 0) FROM produto_estoque WHERE u_delete IS NULL AND id_produto = " +
        database.Escapar(std::get<0>(lugar)) + " AND id_local = " + database.Escapar(std::get<1>(lugar)) + " AND id_lote " +
        (lote.empty() ? wxString("IS NULL") : "= " + database.Escapar(lote))).linhas[0][0], saldo);
    return saldo;
}

wxString ClassEstoque::OndeTemSaldo(const wxString& tabela, const wxString& id) const
{
    const wxString coluna = tabela == "produto" ? "id_produto" : tabela == "local_estoque" ? "id_local" : "id_lote";
    const DataSet dados = database.Execute("SELECT p.nome, l.nome, SUM(e.quantidade) FROM produto_estoque e JOIN produto p ON p.id = e.id_produto "
        "JOIN local_estoque l ON l.id = e.id_local WHERE e.u_delete IS NULL AND e." + coluna + " = " + database.Escapar(id) +
        " GROUP BY e.id_produto, e.id_local, e.id_lote, p.nome, l.nome HAVING ABS(SUM(e.quantidade)) > 0.000001 ORDER BY e.id_produto, e.id_local LIMIT 1");
    if (dados.linhas.empty()) {
        return wxString();
    }
    double saldo = 0;
    LerNumero(dados.linhas[0][2], saldo);
    return wxString::Format("%s de \"%s\", em \"%s\"", Mostrar(saldo), dados.linhas[0][0], dados.linhas[0][1]);
}

wxString ClassEstoque::LoteParaSair(const wxString& produto, const wxString& local) const
{
    const DataSet dados = database.Execute("SELECT t.id FROM produto_lote t JOIN produto_estoque e ON e.id_lote = t.id WHERE e.u_delete IS NULL "
        "AND e.id_produto = " + database.Escapar(produto) + " AND e.id_local = " + database.Escapar(local) +
        " GROUP BY t.id, t.validade HAVING SUM(e.quantidade) > 0.000001 ORDER BY CASE WHEN t.validade < " + SqlHoje() +
        " THEN 1 ELSE 0 END, t.validade IS NULL, t.validade, t.id LIMIT 1");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

void ClassEstoque::AcertarTransferencia(const wxString& saida)
{
    const auto valor = [this](const wxString& texto) { return texto.empty() ? wxString("NULL") : database.Escapar(texto); };
    const wxString usuario = database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
    const std::vector<wxString> origem = database.Execute("SELECT id_produto, id_local_destino, id_lote, data, historico, -quantidade, "
        "CASE WHEN tipo = 'T' AND u_delete IS NULL THEN 1 ELSE 0 END FROM produto_estoque WHERE id = " + database.Escapar(saida)).linhas.at(0);
    const DataSet entrada = database.Execute("SELECT id FROM produto_estoque WHERE id_transferencia = " + database.Escapar(saida) +
        " ORDER BY id LIMIT 1"); // uma so, mesmo que ja tenha sido excluida
    if (origem[6] != "1") {
        if (!entrada.linhas.empty()) {
            database.Execute("UPDATE produto_estoque SET u_delete = " + usuario + ", ts_delete = " + database.SqlAgora() +
                " WHERE id = " + database.Escapar(entrada.linhas[0][0]) + " AND u_delete IS NULL");
        }
        return;
    }
    if (entrada.linhas.empty()) {
        database.Execute("INSERT INTO produto_estoque(id_produto, id_local, id_lote, data, tipo, historico, quantidade, id_transferencia, "
            "u_insert, ts_insert) VALUES(" + valor(origem[0]) + ", " + valor(origem[1]) + ", " + valor(origem[2]) + ", " + valor(origem[3]) +
            ", 'T', " + valor(origem[4]) + ", " + valor(origem[5]) + ", " + database.Escapar(saida) + ", " + usuario + ", " + database.SqlAgora() + ")");
        return;
    }
    database.Execute("UPDATE produto_estoque SET id_produto = " + valor(origem[0]) + ", id_local = " + valor(origem[1]) + ", id_lote = " +
        valor(origem[2]) + ", data = " + valor(origem[3]) + ", historico = " + valor(origem[4]) + ", quantidade = " + valor(origem[5]) +
        ", u_edit = " + usuario + ", ts_edit = " + database.SqlAgora() + ", u_delete = NULL, ts_delete = NULL WHERE id = " +
        database.Escapar(entrada.linhas[0][0]));
}

void ClassEstoque::Guardar(const Lugar& lugar)
{
    if (!std::get<0>(lugar).empty() && !std::get<1>(lugar).empty()) {
        antes[lugar] = Saldo(lugar);
    }
}

void ClassEstoque::Conferir(void) const
{
    for (const auto& item : antes) {
        const double saldo = Saldo(item.first);
        if (saldo > -TOLERANCIA || saldo > item.second - TOLERANCIA) {
            continue;
        }
        const wxString& id_lote = std::get<2>(item.first);
        const DataSet lote = database.Execute("SELECT lote, validade FROM produto_lote WHERE id = " + database.Escapar(id_lote));
        wxString do_lote;
        if (!lote.linhas.empty()) {
            wxDateTime validade;
            validade.ParseISODate(lote.linhas[0][1].Left(10));
            do_lote = !lote.linhas[0][0].empty() ? wxString::Format(L" do lote \"%s\"", lote.linhas[0][0]) :
                wxString::Format(L" do lote que vence em %s", DateTextCtrl::DataParaTexto(validade));
        }
        throw ERPException(wxString::Format(L"Não há estoque suficiente. Em \"%s\", o saldo de \"%s\"%s é %s, e ficaria em %s.",
            Nome("local_estoque", "nome", std::get<1>(item.first)), Nome("produto", "nome", std::get<0>(item.first)), do_lote,
            Mostrar(item.second), Mostrar(saldo)));
    }
}

wxString ClassEstoque::SqlSaldos(Agrupar agrupar, bool zerados) const
{
    const wxString por_lote = "SELECT e.id_produto, e.id_local, e.id_lote, SUM(e.quantidade) AS saldo, "
        "SUM(CASE WHEN t.validade < " + SqlHoje() + " THEN 0 ELSE e.quantidade END) AS disponivel "
        "FROM produto_estoque e LEFT JOIN produto_lote t ON t.id = e.id_lote WHERE e.u_delete IS NULL GROUP BY e.id_produto, e.id_local, e.id_lote";
    const wxString por_local = "SELECT s.id_produto, s.id_local, SUM(s.disponivel) AS disponivel FROM (" + por_lote + ") s GROUP BY s.id_produto, s.id_local";
    // O que cada kit e composto gasta, ja com os ingredientes dos compostos que estao no kit: o mesmo
    // produto pode vir dos dois jeitos. O que nao controla estoque nao limita.
    const wxString gastos = "SELECT i.id_produto, i.id_ingrediente AS id_item, i.quantidade FROM produto_composicao i "
        "JOIN produto p ON p.id = i.id_produto AND p.tipo = 'C' JOIN produto g ON g.id = i.id_ingrediente AND g.nao_controla_estoque = 0 WHERE i.u_delete IS NULL "
        "UNION ALL SELECT k.id_produto, k.id_componente, k.quantidade FROM produto_kit k JOIN produto p ON p.id = k.id_produto AND p.tipo = 'K' "
        "JOIN produto c ON c.id = k.id_componente AND c.tipo <> 'C' AND c.nao_controla_estoque = 0 WHERE k.u_delete IS NULL "
        "UNION ALL SELECT k.id_produto, i.id_ingrediente, k.quantidade * i.quantidade FROM produto_kit k JOIN produto p ON p.id = k.id_produto AND p.tipo = 'K' "
        "JOIN produto c ON c.id = k.id_componente AND c.tipo = 'C' JOIN produto_composicao i ON i.id_produto = c.id AND i.u_delete IS NULL "
        "JOIN produto g ON g.id = i.id_ingrediente AND g.nao_controla_estoque = 0 WHERE k.u_delete IS NULL";
    // Quantos dao para montar em cada local, pelo item que acaba primeiro.
    const wxString menor = "MIN(COALESCE(s.disponivel, 0) / g.quantidade)";
    const wxString montados = "SELECT g.id_produto, l.id AS id_local, CASE WHEN " + menor + " > 0 THEN " + database.SqlInteiro(menor + " + 0.000001") +
        " ELSE 0 END AS disponivel FROM (SELECT t.id_produto, t.id_item, SUM(t.quantidade) AS quantidade FROM (" + gastos +
        ") t GROUP BY t.id_produto, t.id_item) g JOIN local_estoque l ON l.u_delete IS NULL LEFT JOIN (" + por_local +
        ") s ON s.id_produto = g.id_item AND s.id_local = l.id GROUP BY g.id_produto, l.id";
    const wxString tudo = "(SELECT s.id_produto, s.id_local, s.id_lote, s.saldo, s.disponivel, 0 AS a_receber FROM (" + por_lote +
        ") s UNION ALL SELECT m.id_produto, m.id_local, NULL, m.disponivel, m.disponivel, 0 FROM (" + montados +
        ") m UNION ALL SELECT a.id_produto, a.id_local, NULL, 0, 0, a.quantidade FROM (" + ClassRecebimentoPedido::SqlAReceber() + ") a) r";

    wxString campos = "p.id AS id, p.sku AS sku, p.nome AS nome, u.sigla AS un", grupo = "p.id, p.sku, p.nome, u.sigla";
    wxString origem = "produto p LEFT JOIN unidade u ON u.id = p.id_unidade ";
    if (agrupar == Agrupar::Produto) {
        origem += "LEFT JOIN " + tudo + " ON r.id_produto = p.id"; // tambem os que nunca tiveram movimento
    }
    else {
        origem += "JOIN " + tudo + " ON r.id_produto = p.id LEFT JOIN local_estoque l ON l.id = r.id_local";
        campos += ", l.nome AS local";
        grupo += ", l.nome, r.id_local";
    }
    if (agrupar == Agrupar::Lote) {
        origem += " LEFT JOIN produto_lote t ON t.id = r.id_lote";
        campos += ", t.lote AS lote, t.validade AS validade";
        grupo += ", t.lote, t.validade, r.id_lote";
    }
    campos += ", ROUND(COALESCE(SUM(r.saldo), 0), 3) AS saldo, ROUND(COALESCE(SUM(r.disponivel), 0), 3) AS disponivel, "
        "ROUND(COALESCE(SUM(r.a_receber), 0), 3) AS a_receber";
    campos += agrupar == Agrupar::Produto ? ", 0 AS id_local" : ", r.id_local AS id_local";
    campos += agrupar == Agrupar::Lote ? ", r.id_lote AS id_lote" : ", 0 AS id_lote";
    return "SELECT " + campos + " FROM " + origem + " WHERE p.u_delete IS NULL AND p.nao_controla_estoque = 0 GROUP BY " + grupo +
        wxString(zerados ? "" : " HAVING ABS(COALESCE(SUM(r.saldo), 0)) > 0.000001 OR SUM(r.a_receber) > 0");
}
