#include "ClassFinanceiro.h"
#include "ClassException.h"
#include "DateTextCtrl.h"

static wxDateTime LerData(const wxString& texto)
{
    wxDateTime data;
    if (!data.ParseISODate(texto.Left(10))) {
        throw ERPException(wxString::Format(L"A data \"%s\" não é válida.", texto));
    }
    return data;
}

bool ClassFinanceiro::DiaUtil(const wxDateTime& dia) const
{
    if (dia.GetWeekDay() == wxDateTime::Sat || dia.GetWeekDay() == wxDateTime::Sun) {
        return false;
    }
    const wxString data = dia.FormatISODate();
    return database.Execute("SELECT 1 FROM feriado WHERE u_delete IS NULL AND (data = " + database.Escapar(data) +
        " OR (todo_ano = 1 AND SUBSTR(data, 6, 5) = " + database.Escapar(data.Mid(5)) + ")) LIMIT 1").linhas.empty();
}

wxString ClassFinanceiro::ProximoDiaUtil(const wxString& data) const
{
    wxDateTime dia = LerData(data);
    while (!DiaUtil(dia)) {
        dia += wxDateSpan::Day();
    }
    return dia.FormatISODate();
}

wxString ClassFinanceiro::VencimentoEmDia(void) const
{
    wxDateTime dia = wxDateTime::Today();
    while (!DiaUtil(dia - wxDateSpan::Day())) {
        dia -= wxDateSpan::Day();
    }
    return dia.FormatISODate();
}

std::vector<ClassFinanceiro::Parcela> ClassFinanceiro::Dividir(const Decimal& valor, const wxString& vencimento, int quantidade, int dias)
{
    const Decimal centavo = Decimal(1) / Decimal(100);
    if (quantidade < 1 || valor < centavo * Decimal(quantidade)) {
        throw ERPException(L"O valor é pequeno demais para tantas parcelas.");
    }
    Decimal parte = (valor / Decimal(quantidade)).Arredondar(2);
    if ((valor - parte * Decimal(quantidade - 1)).Sinal() <= 0) { // o arredondamento comeria a ultima
        parte = parte - centavo;
    }
    const wxDateTime primeiro = LerData(vencimento);
    std::vector<Parcela> parcelas;
    for (int i = 0; i < quantidade; i++) {
        // Sempre a partir do primeiro: dia 31, 28 e 31 de novo.
        const wxDateTime dia = primeiro + (dias > 0 ? wxDateSpan::Days(dias * i) : wxDateSpan::Months(i));
        parcelas.push_back({ dia.FormatISODate(), i + 1 < quantidade ? parte : valor - parte * Decimal(quantidade - 1) });
    }
    return parcelas;
}

wxString ClassFinanceiro::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

void ClassFinanceiro::IncluirParcelas(const wxString& id, const std::vector<Parcela>& parcelas)
{
    // O que muda de uma parcela para a outra; o resto e copiado.
    static const wxString IGUAIS = "tipo, data_emissao, id_empresa, id_pessoa, id_conta_corrente, id_forma_pagamento, id_carteira, "
        "id_plano_contas, id_centro_custo, documento, historico, id_nota_fiscal";
    const wxString titulo = database.Escapar(id);
    const auto valores = [&](size_t i) {
        const Parcela& parcela = parcelas[i];
        return std::vector<wxString>{ parcela.valor.Texto(2), database.Escapar(parcela.vencimento),
            database.Escapar(ProximoDiaUtil(parcela.vencimento)), wxString::Format("%d", static_cast<int>(i + 1)),
            wxString::Format("%d", static_cast<int>(parcelas.size())), titulo };
    };
    static const std::vector<wxString> MUDAM = { "valor", "data_vencimento", "data_prevista", "parcela", "parcelas", "id_primeira_parcela" };

    const std::vector<wxString> primeira = valores(0);
    wxString mudancas;
    for (size_t i = 0; i < MUDAM.size(); i++) {
        mudancas += (i ? ", " : "") + MUDAM[i] + " = " + primeira[i];
    }
    database.Execute("UPDATE movimento_financeiro SET " + mudancas + " WHERE id = " + titulo);

    for (size_t i = 1; i < parcelas.size(); i++) {
        wxString campos, dados;
        const std::vector<wxString> desta = valores(i);
        for (size_t j = 0; j < MUDAM.size(); j++) {
            campos += MUDAM[j] + ", ";
            dados += desta[j] + ", ";
        }
        database.Execute("INSERT INTO movimento_financeiro(" + campos + IGUAIS + ", u_insert, ts_insert) SELECT " + dados + IGUAIS +
            ", " + SqlUsuario() + ", " + database.SqlAgora() + " FROM movimento_financeiro WHERE id = " + titulo);
        const wxString nova = wxString::Format("%lld", database.UltimoId());
        database.Execute("INSERT INTO movimento_financeiro_rateio(id_movimento_financeiro, id_plano_contas, id_centro_custo, percentual, "
            "u_insert, ts_insert) SELECT " + nova + ", id_plano_contas, id_centro_custo, percentual, " + SqlUsuario() + ", " +
            database.SqlAgora() + " FROM movimento_financeiro_rateio WHERE u_delete IS NULL AND id_movimento_financeiro = " + titulo +
            " ORDER BY id");
    }
}

wxString ClassFinanceiro::SqlOutrasEmAberto(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT id_primeira_parcela FROM movimento_financeiro WHERE id_primeira_parcela IS NOT NULL AND id = " +
        database.Escapar(id));
    return dados.linhas.empty() ? wxString("1 = 0") : "u_delete IS NULL AND data_pagto IS NULL AND id_primeira_parcela = " +
        database.Escapar(dados.linhas[0][0]) + " AND id <> " + database.Escapar(id);
}

int ClassFinanceiro::OutrasEmAberto(const wxString& id) const
{
    long total = 0;
    database.Execute("SELECT COUNT(*) FROM movimento_financeiro WHERE " + SqlOutrasEmAberto(id)).linhas[0][0].ToLong(&total);
    return static_cast<int>(total);
}

void ClassFinanceiro::ExcluirOutrasEmAberto(const wxString& id)
{
    database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE " +
        SqlOutrasEmAberto(id));
}

void ClassFinanceiro::ConferirPlano(const wxString& id, const std::string& campo) const
{
    if (id.empty()) {
        return;
    }
    const DataSet dados = database.Execute("SELECT codigo, nome FROM plano_contas WHERE id = " + database.Escapar(id) +
        " AND EXISTS(SELECT 1 FROM plano_contas f WHERE f.u_delete IS NULL AND f.id_pai = plano_contas.id)");
    if (!dados.linhas.empty()) {
        throw CampoException(wxString::Format(L"A conta \"%s %s\" do plano de contas tem outras abaixo dela. Escolha uma das que ficam dentro dela.",
            dados.linhas[0][0], dados.linhas[0][1]), campo);
    }
}

void ClassFinanceiro::ConferirConta(const wxString& id, const wxString& empresa, const std::string& campo) const
{
    if (id.empty()) {
        return;
    }
    const wxString conta = database.Escapar(id);
    const DataSet dados = database.Execute("SELECT ativo, nome FROM conta_corrente WHERE id = " + conta);
    if (dados.linhas.empty()) {
        return;
    }
    if (dados.linhas[0][0] != "1") {
        throw CampoException(wxString::Format(L"A conta corrente \"%s\" não está ativa.", dados.linhas[0][1]), campo);
    }
    const DataSet empresas = database.Execute("SELECT id_empresa FROM conta_corrente_empresa WHERE u_delete IS NULL AND id_conta_corrente = " + conta);
    bool serve = empresas.linhas.empty(); // sem nenhuma, a conta e de todas
    for (const auto& linha : empresas.linhas) {
        serve = serve || linha[0] == empresa;
    }
    if (!serve) {
        throw CampoException(wxString::Format(L"A conta corrente \"%s\" não pode ser usada por esta empresa. As empresas de cada conta ficam no cadastro dela.",
            dados.linhas[0][1]), campo);
    }
}

void ClassFinanceiro::ConferirEmAberto(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT tipo, data_pagto FROM movimento_financeiro WHERE data_pagto IS NOT NULL AND id = " + database.Escapar(id));
    if (!dados.linhas.empty()) {
        throw ERPException(wxString::Format(dados.linhas[0][0] == "R" ?
            L"Esta conta foi recebida em %s, e não pode mais ser alterada nem excluída." :
            L"Esta conta foi paga em %s, e não pode mais ser alterada nem excluída.", DateTextCtrl::DataParaTexto(LerData(dados.linhas[0][1]))));
    }
}
