#include "ClassFinanceiro.h"
#include "ClassAdiantamento.h"
#include "ClassException.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <algorithm>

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

wxString ClassFinanceiro::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

void ClassFinanceiro::IncluirParcelas(const wxString& id, const std::vector<ClassParcelas::Parcela>& parcelas)
{
    // O que muda de uma parcela para a outra; o resto e copiado.
    static const wxString IGUAIS = "tipo, data_emissao, id_empresa, id_pessoa, id_conta_corrente, id_forma_pagamento, id_carteira, "
        "id_plano_contas, id_centro_custo, documento, historico, id_nota_fiscal, id_compra, id_devolucao, id_pedido_compra";
    const wxString titulo = database.Escapar(id);
    const auto valores = [&](size_t i) {
        const ClassParcelas::Parcela& parcela = parcelas[i];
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
            L"Esta conta foi recebida em %s. Para alterar ou excluir, estorne antes, no botão Baixas." :
            L"Esta conta foi paga em %s. Para alterar ou excluir, estorne antes, no botão Baixas.", DateTextCtrl::DataParaTexto(LerData(dados.linhas[0][1]))));
    }
}

Decimal ClassFinanceiro::LerValor(const wxString& texto)
{
    wxString numero = texto.Strip(wxString::both);
    if (numero.empty()) {
        return Decimal();
    }
    if (numero.Contains(",")) { // 1.234,56
        numero.Replace(".", wxEmptyString);
    }
    Decimal valor;
    if (!Decimal::Ler(numero, valor)) {
        throw ERPException(wxString::Format(L"O valor \"%s\" não é um número.", texto));
    }
    if (valor.Sinal() < 0) {
        throw ERPException(L"O valor não pode ser negativo.");
    }
    if (valor != valor.Arredondar(2)) {
        throw ERPException(L"O valor pode ter até 2 casas depois da vírgula.");
    }
    return valor;
}

Decimal ClassFinanceiro::Total(const TituloBaixa& titulo, bool pagar)
{
    return titulo.valor + titulo.juros - titulo.desconto + (pagar ? titulo.tarifa : -titulo.tarifa);
}

wxString ClassFinanceiro::DataDoCredito(const wxString& data, int dias) const
{
    return dias > 0 ? ProximoDiaUtil((LerData(data) + wxDateSpan::Days(dias)).FormatISODate()) : data;
}

std::vector<ClassFinanceiro::Parte> ClassFinanceiro::Repartir(const TituloBaixa& titulo, bool pagar, std::vector<Decimal>& resta)
{
    static const Decimal CENTAVO = Decimal(1) / Decimal(100);
    std::vector<Parte> partes;
    size_t maior = 0;
    Decimal falta = Total(titulo, pagar);
    for (size_t i = 0; i < resta.size() && falta.Sinal() > 0; i++) {
        if (resta[i].Sinal() <= 0) {
            continue;
        }
        const Decimal dinheiro = resta[i] < falta ? resta[i] : falta;
        resta[i] = resta[i] - dinheiro;
        falta = falta - dinheiro;
        partes.push_back({ i, dinheiro });
        if (partes[maior].dinheiro < dinheiro) {
            maior = partes.size() - 1;
        }
    }
    // O desconto e a tarifa ficam na parte maior, e os juros tambem, se couberem: cada parte precisa
    // pagar ao menos um centavo da conta.
    Decimal juros = titulo.juros;
    partes[maior].desconto = titulo.desconto;
    partes[maior].tarifa = titulo.tarifa;
    const auto valor = [pagar](const Parte& parte) {
        return parte.dinheiro - parte.juros + parte.desconto + (pagar ? -parte.tarifa : parte.tarifa);
    };
    for (size_t i = 0; i < partes.size(); i++) {
        Parte& parte = partes[i == 0 ? maior : i <= maior ? i - 1 : i];
        const Decimal cabe = valor(parte) - CENTAVO;
        parte.juros = cabe < juros ? cabe : juros;
        juros = juros - parte.juros;
        parte.valor = valor(parte);
        if (parte.juros.Sinal() < 0) {
            juros = Decimal(1); // nem a tarifa coube
            break;
        }
    }
    if (juros.Sinal() != 0) {
        throw ERPException(wxString::Format(L"Não dá para dividir a conta %s entre estas formas de pagamento. Baixe em duas vezes.", titulo.id));
    }
    return partes;
}

void ClassFinanceiro::ConferirBaixa(const Baixa& baixa) const
{
    if (baixa.titulos.empty() || baixa.pagamentos.empty()) {
        throw ERPException(L"Escolha as contas e a forma de pagamento.");
    }
    LerData(baixa.data);
    Decimal contas, dinheiro;
    for (const TituloBaixa& titulo : baixa.titulos) {
        if (titulo.valor.Sinal() <= 0) {
            throw ERPException(wxString::Format(L"Informe quanto da conta %s vai ser baixado.", titulo.id));
        }
        if (titulo.valor > titulo.aberto) {
            throw ERPException(wxString::Format(L"O valor da conta %s passa do que está em aberto, que é %s. O que for a mais vai em Juros.",
                titulo.id, FormatarNumero(titulo.aberto.Texto(2), 2)));
        }
        for (const Decimal* ajuste : { &titulo.juros, &titulo.desconto, &titulo.tarifa }) {
            if (ajuste->Sinal() < 0) {
                throw ERPException(L"O valor não pode ser negativo.");
            }
        }
        const Decimal total = Total(titulo, baixa.pagar);
        if (total.Sinal() <= 0) {
            throw ERPException(wxString::Format(L"Na conta %s, o total precisa ser maior que zero.", titulo.id));
        }
        contas += total;
    }
    for (const Pagamento& pagamento : baixa.pagamentos) {
        if (pagamento.forma.empty()) {
            throw ERPException(L"Escolha a forma de pagamento.");
        }
        if (pagamento.conta.empty()) {
            throw ERPException(baixa.pagar ? L"Escolha a conta corrente de onde o dinheiro sai." : L"Escolha a conta corrente em que o dinheiro entra.");
        }
        if (pagamento.valor.Sinal() <= 0) {
            throw ERPException(L"O valor de cada forma de pagamento precisa ser maior que zero.");
        }
        if (LerData(pagamento.data) < LerData(baixa.data)) {
            throw ERPException(baixa.pagar ? L"O dinheiro não pode sair da conta corrente antes do pagamento." :
                L"O dinheiro não pode entrar na conta corrente antes do recebimento.");
        }
        dinheiro += pagamento.valor;
    }
    if (contas != dinheiro) {
        throw ERPException(wxString::Format(L"O total das contas é %s, e o das formas de pagamento é %s. Acerte os valores.",
            FormatarNumero(contas.Texto(2), 2), FormatarNumero(dinheiro.Texto(2), 2)));
    }
}

std::vector<wxString> ClassFinanceiro::AvisosDaBaixa(const Baixa& baixa) const
{
    static const int MUITOS_DIAS = 60;
    std::vector<wxString> avisos;
    const wxDateTime data = LerData(baixa.data);
    if (data > wxDateTime::Today()) {
        avisos.push_back(baixa.pagar ? L"A data do pagamento ainda não chegou." : L"A data do recebimento ainda não chegou.");
    }
    int antes = 0, depois = 0;
    for (const TituloBaixa& titulo : baixa.titulos) {
        const DataSet dados = database.Execute("SELECT data_vencimento FROM movimento_financeiro WHERE data_vencimento IS NOT NULL AND id = " +
            database.Escapar(titulo.id));
        if (!dados.linhas.empty()) {
            const wxDateTime vencimento = LerData(dados.linhas[0][0]);
            antes += data < vencimento;
            depois += data > vencimento + wxDateSpan::Days(MUITOS_DIAS);
        }
    }
    const auto contas = [](int total) { return total == 1 ? wxString("1 conta") : wxString::Format("%d contas", total); };
    if (antes > 0) {
        avisos.push_back(wxString::Format(L"A data é antes do vencimento de %s.", contas(antes)));
    }
    if (depois > 0) {
        avisos.push_back(wxString::Format(L"A data é mais de %d dias depois do vencimento de %s.", MUITOS_DIAS, contas(depois)));
    }
    return avisos;
}

wxString ClassFinanceiro::Separar(const wxString& titulo)
{
    static const wxString IGUAIS = "tipo, data_emissao, data_vencimento, data_prevista, parcela, parcelas, id_primeira_parcela, id_empresa, id_pessoa, "
        "id_carteira, id_plano_contas, id_centro_custo, documento, historico, id_nota_fiscal, id_compra, id_devolucao, id_pedido_compra";
    const wxString id = database.Escapar(titulo);
    database.Execute("INSERT INTO movimento_financeiro(" + IGUAIS + ", valor, id_parcial, u_insert, ts_insert) SELECT " + IGUAIS + ", 0, " +
        database.Escapar(Raiz(titulo)) + ", " + SqlUsuario() + ", " + database.SqlAgora() + " FROM movimento_financeiro WHERE id = " + id);
    const wxString parte = wxString::Format("%lld", database.UltimoId());
    database.Execute("INSERT INTO movimento_financeiro_rateio(id_movimento_financeiro, id_plano_contas, id_centro_custo, percentual, u_insert, ts_insert) SELECT " +
        parte + ", id_plano_contas, id_centro_custo, percentual, " + SqlUsuario() + ", " + database.SqlAgora() +
        " FROM movimento_financeiro_rateio WHERE u_delete IS NULL AND id_movimento_financeiro = " + id + " ORDER BY id");
    return parte;
}

wxString ClassFinanceiro::Abater(const wxString& id, const Decimal& valor, const wxString& data, const wxString& historico)
{
    const DataSet dados = database.Execute("SELECT valor FROM movimento_financeiro WHERE u_delete IS NULL AND data_pagto IS NULL AND id = " + database.Escapar(id));
    Decimal aberto;
    if (dados.linhas.empty() || !Decimal::Ler(dados.linhas[0][0], aberto)) {
        throw ERPException(wxString::Format(L"A conta %s não está em aberto.", id));
    }
    const Decimal parte = aberto.Sinal() < 0 ? -valor : valor, resta = aberto - parte;
    if (valor.Sinal() <= 0 || (resta.Sinal() != 0 && resta.Sinal() != aberto.Sinal())) {
        throw ERPException(wxString::Format(L"O valor abatido da conta %s passa do que está em aberto.", id));
    }
    const wxString pago = resta.Sinal() == 0 ? id : Separar(id);
    database.Execute("UPDATE movimento_financeiro SET valor = " + parte.Texto(2) + ", data_pagto = " + database.Escapar(data) + ", id_conta_corrente = NULL, historico_pagto = " +
        database.Escapar(historico.Left(255)) + " WHERE id = " + database.Escapar(pago));
    if (pago != id) {
        database.Execute("UPDATE movimento_financeiro SET valor = " + resta.Texto(2) + " WHERE id = " + database.Escapar(id));
    }
    return pago;
}

void ClassFinanceiro::Baixar(const Baixa& baixa, const std::function<void(const std::vector<wxString>&)>& ao_baixar)
{
    ConferirBaixa(baixa);
    wxString ids;
    for (const TituloBaixa& titulo : baixa.titulos) {
        ids += (ids.empty() ? "" : ", ") + database.Escapar(titulo.id);
    }
    const wxString tipo = baixa.pagar ? "P" : "R";
    const auto texto = [this](const wxString& valor) { return valor.empty() ? wxString("NULL") : database.Escapar(valor); };
    const wxString editado = "u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora();

    Transacao transacao(database);
    // Antes de ler: prende os registros, para outra pessoa nao baixar os mesmos ao mesmo tempo.
    database.Execute("UPDATE movimento_financeiro SET " + editado + " WHERE id IN (" + ids + ") AND data_pagto IS NULL AND u_delete IS NULL");
    std::vector<wxString> pagos;
    std::vector<Decimal> resta;
    for (const Pagamento& pagamento : baixa.pagamentos) {
        resta.push_back(pagamento.valor);
    }
    for (const TituloBaixa& titulo : baixa.titulos) {
        const wxString id = database.Escapar(titulo.id);
        const DataSet dados = database.Execute("SELECT valor, id_empresa FROM movimento_financeiro WHERE u_delete IS NULL AND data_pagto IS NULL AND tipo = " +
            database.Escapar(tipo) + " AND id = " + id);
        Decimal aberto;
        if (dados.linhas.empty() || !Decimal::Ler(dados.linhas[0][0], aberto) || (baixa.pagar ? -aberto : aberto) != titulo.aberto) {
            throw ERPException(wxString::Format(L"A conta %s mudou enquanto esta tela estava aberta. Feche e abra de novo.", titulo.id));
        }
        for (const Pagamento& pagamento : baixa.pagamentos) {
            ConferirConta(pagamento.conta, dados.linhas[0][1], "");
            ConferirPeriodo(pagamento.conta, pagamento.data, "");
        }
        const bool toda = titulo.valor == titulo.aberto;
        const auto sinal = [&](const Decimal& valor) { return baixa.pagar ? -valor : valor; };
        const std::vector<Parte> partes = Repartir(titulo, baixa.pagar, resta);
        for (size_t i = 0; i < partes.size(); i++) {
            const Parte& parte = partes[i];
            const Pagamento& pagamento = baixa.pagamentos[parte.pagamento];
            wxString pago = titulo.id; // toda paga, a primeira parte e o proprio registro
            if (!toda || i > 0) {
                pago = Separar(titulo.id);
            }
            database.Execute("UPDATE movimento_financeiro SET valor = " + sinal(parte.valor).Texto(2) + ", data_pagto = " + database.Escapar(pagamento.data) +
                ", id_conta_corrente = " + database.Escapar(pagamento.conta) + ", id_forma_pagamento = " + database.Escapar(pagamento.forma) +
                ", documento_pagto = " + texto(baixa.documento) + ", historico_pagto = " + texto(baixa.historico) + " WHERE id = " + database.Escapar(pago));
            pagos.push_back(pago);
            IncluirAjuste(pago, "J", sinal(parte.juros));
            IncluirAjuste(pago, "D", -sinal(parte.desconto));
            IncluirAjuste(pago, "F", -parte.tarifa);
        }
        if (!toda) {
            database.Execute("UPDATE movimento_financeiro SET valor = " + sinal(titulo.aberto - titulo.valor).Texto(2) + " WHERE id = " + id);
        }
    }
    if (ao_baixar) {
        ao_baixar(pagos);
    }
    transacao.Confirmar();
}

wxString ClassFinanceiro::PlanoDoAjuste(const char* uso) const
{
    const DataSet dados = database.Execute("SELECT id FROM plano_contas WHERE u_delete IS NULL AND uso_baixa = " + database.Escapar(uso) +
        " AND NOT EXISTS(SELECT 1 FROM plano_contas f WHERE f.u_delete IS NULL AND f.id_pai = plano_contas.id) ORDER BY id LIMIT 1");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

void ClassFinanceiro::IncluirAjuste(const wxString& pagamento, const char* tipo, const Decimal& valor)
{
    if (valor.Sinal() == 0) {
        return;
    }
    const wxString id = database.Escapar(pagamento);
    const bool entra = valor.Sinal() > 0;
    const wxString que(tipo);
    const wxString plano = PlanoDoAjuste(que == "F" ? "TF" : que == "J" ? (entra ? "JR" : "JP") : (entra ? "DO" : "DC"));
    const wxString nome = que == "F" ? "Tarifa" : que == "J" ? "Juros" : "Desconto";
    // Sem conta para ele no plano, fica na da conta paga.
    database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, data_vencimento, data_prevista, data_pagto, id_titulo, historico, "
        "id_plano_contas, id_empresa, id_pessoa, id_conta_corrente, id_forma_pagamento, id_carteira, id_centro_custo, documento, documento_pagto, "
        "historico_pagto, id_nota_fiscal, u_insert, ts_insert) SELECT " + database.Escapar(que) + ", " + valor.Texto(2) +
        ", data_pagto, data_pagto, data_pagto, data_pagto, id, " + database.Escapar(nome + " da conta " + Raiz(pagamento)) + ", " +
        (plano.empty() ? wxString("id_plano_contas") : plano) + ", id_empresa, id_pessoa, id_conta_corrente, id_forma_pagamento, id_carteira, "
        "id_centro_custo, documento, documento_pagto, historico_pagto, id_nota_fiscal, " + SqlUsuario() + ", " + database.SqlAgora() +
        " FROM movimento_financeiro WHERE id = " + id);
    const wxString novo = wxString::Format("%lld", database.UltimoId());
    database.Execute("INSERT INTO movimento_financeiro_rateio(id_movimento_financeiro, id_plano_contas, id_centro_custo, percentual, u_insert, "
        "ts_insert) SELECT " + novo + ", " + (plano.empty() ? "id_plano_contas" : "NULL") + ", id_centro_custo, percentual, " + SqlUsuario() + ", " +
        database.SqlAgora() + " FROM movimento_financeiro_rateio WHERE u_delete IS NULL AND id_movimento_financeiro = " + id + " ORDER BY id");
}

wxString ClassFinanceiro::Raiz(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT id_parcial FROM movimento_financeiro WHERE id_parcial IS NOT NULL AND id = " + database.Escapar(id));
    return dados.linhas.empty() ? id : dados.linhas[0][0];
}

wxString ClassFinanceiro::Vigente(const wxString& id) const
{
    if (!database.Execute("SELECT 1 FROM movimento_financeiro WHERE u_delete IS NULL AND id = " + database.Escapar(id)).linhas.empty()) {
        return id;
    }
    const wxString raiz = database.Escapar(Raiz(id));
    const DataSet dados = database.Execute("SELECT id FROM movimento_financeiro WHERE u_delete IS NULL AND (id = " + raiz + " OR id_parcial = " + raiz +
        ") ORDER BY CASE WHEN data_pagto IS NULL THEN 0 ELSE 1 END, id LIMIT 1");
    return dados.linhas.empty() ? id : dados.linhas[0][0];
}

DataSet ClassFinanceiro::Pagamentos(const wxString& id) const
{
    const wxString raiz = database.Escapar(Raiz(id));
    const auto ajuste = [](const char* tipo) {
        return wxString::Format("(SELECT SUM(a.valor) FROM movimento_financeiro a WHERE a.u_delete IS NULL AND a.id_titulo = m.id AND a.tipo = '%s')", tipo);
    };
    DataSet dados = database.Execute("SELECT m.id, m.data_pagto, CASE WHEN m.id_conta_corrente IS NULL THEN 'Adiantamento' ELSE f.nome END, c.nome, m.valor, " + ajuste("J") + ", " + ajuste("D") + ", " + ajuste("F") +
        ", 0, m.documento_pagto, m.historico_pagto FROM movimento_financeiro m LEFT JOIN forma_pagamento f ON f.id = m.id_forma_pagamento "
        "LEFT JOIN conta_corrente c ON c.id = m.id_conta_corrente WHERE m.u_delete IS NULL AND m.data_pagto IS NOT NULL AND (m.id = " + raiz +
        " OR m.id_parcial = " + raiz + ") ORDER BY m.data_pagto, m.id");
    const std::vector<std::pair<const char*, const wchar_t*>> colunas = { { "id", L"Código" }, { "data_pagto", L"Data" }, { "forma", L"Forma" },
        { "conta", L"Conta corrente" }, { "valor", L"Valor da conta" }, { "juros", L"Juros" }, { "desconto", L"Desconto" }, { "tarifa", L"Tarifa" },
        { "total", L"Total" }, { "documento", L"Documento" }, { "historico", L"Histórico" } };
    enum { DATA = 1, VALOR = 4, TOTAL = 8 };
    dados.colunas.resize(colunas.size());
    for (size_t i = 0; i < colunas.size(); i++) {
        dados.colunas[i].nome = colunas[i].first;
        dados.colunas[i].titulo = colunas[i].second;
        dados.colunas[i].numerica = i >= VALOR && i <= TOTAL;
    }
    for (auto& linha : dados.linhas) {
        linha[DATA] = DateTextCtrl::DataParaTexto(LerData(linha[DATA]));
        Decimal total;
        for (size_t i = VALOR; i < TOTAL; i++) {
            Decimal valor;
            Decimal::Ler(linha[i], valor); // vazio e zero
            total += valor;
            linha[i] = valor.Sinal() == 0 ? wxString() : FormatarNumero((valor.Sinal() < 0 ? -valor : valor).Texto(2), 2);
        }
        linha[TOTAL] = FormatarNumero((total.Sinal() < 0 ? -total : total).Texto(2), 2);
    }
    return dados;
}

// Fica um so registro em aberto por conta, com a soma dos que estavam: a propria conta ou, se ela
// esta paga, o mais antigo.
void ClassFinanceiro::Juntar(const wxString& raiz)
{
    const wxString id = database.Escapar(raiz);
    const DataSet dados = database.Execute("SELECT id, valor FROM movimento_financeiro WHERE u_delete IS NULL AND data_pagto IS NULL AND (id = " + id +
        " OR id_parcial = " + id + ") ORDER BY id"); // a conta e sempre a de id menor
    if (dados.linhas.size() < 2) {
        return;
    }
    Decimal soma;
    wxString outros;
    for (size_t i = 0; i < dados.linhas.size(); i++) {
        Decimal valor;
        Decimal::Ler(dados.linhas[i][1], valor);
        soma += valor;
        if (i > 0) {
            outros += (i > 1 ? ", " : "") + dados.linhas[i][0];
        }
    }
    database.Execute("UPDATE movimento_financeiro SET valor = " + soma.Texto(2) + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() +
        " WHERE id = " + dados.linhas[0][0]);
    database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE id IN (" + outros + ")");
}

void ClassFinanceiro::Estornar(const std::vector<wxString>& ids)
{
    Transacao transacao(database);
    ClassAdiantamento adiantamento(database);
    adiantamento.PrenderPedidos(ids);
    for (const wxString& pagamento : ids) {
        const wxString id = database.Escapar(pagamento);
        const wxString editado = "u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora();
        database.Execute("UPDATE movimento_financeiro SET " + editado + " WHERE id = " + id); // prende o registro
        if (database.Execute("SELECT 1 FROM movimento_financeiro WHERE u_delete IS NULL AND data_pagto IS NOT NULL AND tipo IN ('P', 'R') AND id = " +
            id).linhas.empty()) {
            throw ERPException(L"Esta baixa já foi estornada.");
        }
        ConferirLivre(pagamento);
        adiantamento.ConferirEstorno(pagamento);
        database.Execute("UPDATE movimento_financeiro SET data_pagto = NULL, documento_pagto = NULL, historico_pagto = NULL WHERE id = " + id);
        database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() +
            " WHERE u_delete IS NULL AND tipo IN ('J', 'D', 'F') AND id_titulo = " + id);
        Juntar(Raiz(pagamento));
    }
    transacao.Confirmar();
}

// ---- Caixa e bancos

ClassFinanceiro::SaldoInicial ClassFinanceiro::LerSaldoInicial(const wxString& conta) const
{
    SaldoInicial saldo;
    const DataSet dados = database.Execute("SELECT data_pagto, valor FROM movimento_financeiro WHERE u_delete IS NULL AND tipo = 'I' AND "
        "id_conta_corrente = " + database.Escapar(conta) + " ORDER BY id LIMIT 1");
    if (!dados.linhas.empty()) {
        saldo.data = dados.linhas[0][0].Left(10);
        Decimal::Ler(dados.linhas[0][1], saldo.valor);
    }
    return saldo;
}

void ClassFinanceiro::GravarSaldoInicial(const wxString& conta, const SaldoInicial& saldo)
{
    const SaldoInicial antes = LerSaldoInicial(conta);
    if (antes.data == saldo.data && antes.valor == saldo.valor) {
        return;
    }
    const wxString fechada = FechadaAte(conta);
    if (!fechada.empty()) {
        throw CampoException(wxString::Format(L"A conta está fechada até %s, e o saldo inicial não pode mudar.",
            DateTextCtrl::DataParaTexto(LerData(fechada))), "/saldo_inicial");
    }
    const wxString id = database.Escapar(conta);
    const wxString o_atual = " WHERE u_delete IS NULL AND tipo = 'I' AND id_conta_corrente = " + id;
    if (saldo.data.empty()) {
        database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + o_atual);
        return;
    }
    const wxString data = database.Escapar(saldo.data), valor = saldo.valor.Texto(2);
    const wxString primeiro = database.Execute("SELECT MIN(data_pagto) FROM movimento_financeiro WHERE u_delete IS NULL AND tipo <> 'I' AND "
        "id_conta_corrente = " + id).linhas[0][0].Left(10);
    if (!primeiro.empty() && primeiro < saldo.data) { // em ISO, a ordem do texto e a das datas
        throw CampoException(wxString::Format(L"Esta conta já tem lançamentos desde %s. O saldo inicial precisa ser desse dia ou de antes.",
            DateTextCtrl::DataParaTexto(LerData(primeiro))), "/saldo_inicial_data");
    }
    if (!antes.data.empty()) {
        database.Execute("UPDATE movimento_financeiro SET valor = " + valor + ", data_emissao = " + data + ", data_vencimento = " + data +
            ", data_prevista = " + data + ", data_pagto = " + data + ", data_conciliacao = " + data + ", u_edit = " + SqlUsuario() + ", ts_edit = " +
            database.SqlAgora() + o_atual);
        return;
    }
    // A conta pode ser de varias empresas, ou de todas: fica na primeira.
    const DataSet empresa = database.Execute("SELECT e.id_pessoa FROM empresa e LEFT JOIN conta_corrente_empresa c ON c.id_empresa = e.id_pessoa AND "
        "c.u_delete IS NULL AND c.id_conta_corrente = " + id + " WHERE e.u_delete IS NULL ORDER BY CASE WHEN c.id IS NULL THEN 1 ELSE 0 END, c.id, e.id LIMIT 1");
    if (empresa.linhas.empty()) {
        throw ERPException(L"Para informar o saldo inicial, cadastre antes a sua empresa, em Cadastros.");
    }
    database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, data_vencimento, data_prevista, data_pagto, data_conciliacao, id_empresa, "
        "id_conta_corrente, historico, u_insert, ts_insert) VALUES('I', " + valor + ", " + data + ", " + data + ", " + data + ", " + data + ", " + data +
        ", " + empresa.linhas[0][0] + ", " + id + ", 'Saldo inicial', " + SqlUsuario() + ", " + database.SqlAgora() + ")");
}

wxString ClassFinanceiro::FechadaAte(const wxString& conta) const
{
    const DataSet dados = database.Execute("SELECT fechada_ate FROM conta_corrente WHERE fechada_ate IS NOT NULL AND id = " + database.Escapar(conta));
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0].Left(10);
}

void ClassFinanceiro::ConferirPeriodo(const wxString& conta, const wxString& data, const std::string& campo) const
{
    const wxString inicio = LerSaldoInicial(conta).data;
    const wxString fechada = FechadaAte(conta);
    const bool antes = !inicio.empty() && data.Left(10) < inicio;
    if (antes || (!fechada.empty() && data.Left(10) <= fechada)) {
        const DataSet dados = database.Execute("SELECT nome FROM conta_corrente WHERE id = " + database.Escapar(conta));
        throw CampoException(wxString::Format(antes ?
            L"A conta corrente \"%s\" começa em %s, e o saldo inicial dela já inclui o que aconteceu antes." :
            L"A conta corrente \"%s\" está fechada até %s. Use outra data, ou reabra o período na conciliação bancária.",
            dados.linhas.empty() ? conta : dados.linhas[0][0], DateTextCtrl::DataParaTexto(LerData(antes ? inicio : fechada))), campo);
    }
}

void ClassFinanceiro::ConferirLivre(const wxString& id) const
{
    const wxString chave = database.Escapar(id);
    const DataSet dados = database.Execute("SELECT c.fechada_ate, CASE WHEN m.data_pagto <= c.fechada_ate THEN 1 ELSE 0 END FROM movimento_financeiro m "
        "LEFT JOIN conta_corrente c ON c.id = m.id_conta_corrente WHERE m.u_delete IS NULL AND m.data_pagto IS NOT NULL AND (m.id = " + chave +
        " OR m.id_transferencia = " + chave + " OR m.id_titulo = " + chave + ") AND (m.data_conciliacao IS NOT NULL OR m.data_pagto <= c.fechada_ate) "
        "ORDER BY 2 DESC LIMIT 1");
    if (dados.linhas.empty()) {
        return;
    }
    if (dados.linhas[0][1] == "1") {
        throw ERPException(wxString::Format(L"Este lançamento é de um período fechado, até %s. Reabra antes o período, na conciliação bancária.",
            DateTextCtrl::DataParaTexto(LerData(dados.linhas[0][0]))));
    }
    throw ERPException(L"Este lançamento está conciliado com o banco. Desfaça antes a conciliação.");
}

void ClassFinanceiro::AcertarLancamento(const wxString& id)
{
    const wxString chave = database.Escapar(id);
    database.Execute("UPDATE movimento_financeiro SET data_emissao = data_pagto, data_vencimento = data_pagto, data_prevista = data_pagto WHERE id = " + chave);
    const DataSet dados = database.Execute("SELECT u_delete, ts_delete, valor, data_pagto, id_empresa, id_conta_destino, id_forma_pagamento, documento, historico "
        "FROM movimento_financeiro WHERE tipo = 'T' AND id_transferencia IS NULL AND id = " + chave);
    if (dados.linhas.empty()) {
        return; // nao e uma transferencia
    }
    const std::vector<wxString>& saida = dados.linhas[0];
    const wxString entrada = " WHERE u_delete IS NULL AND id_transferencia = " + chave;
    if (!saida[1].empty()) {
        database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + entrada);
        return;
    }
    Decimal valor;
    Decimal::Ler(saida[2], valor);
    const auto texto = [this](const wxString& valor) { return valor.empty() ? wxString("NULL") : database.Escapar(valor); };
    const wxString data = texto(saida[3].Left(10));
    const std::vector<std::pair<wxString, wxString>> campos = { { "valor", (-valor).Texto(2) }, { "data_pagto", data }, { "data_emissao", data },
        { "data_vencimento", data }, { "data_prevista", data }, { "id_empresa", texto(saida[4]) }, { "id_conta_corrente", texto(saida[5]) },
        { "id_forma_pagamento", texto(saida[6]) }, { "documento", texto(saida[7]) }, { "historico", texto(saida[8]) } };
    const bool nova = database.Execute("SELECT 1 FROM movimento_financeiro" + entrada).linhas.empty();
    wxString nomes, valores, mudancas;
    for (const auto& campo : campos) {
        nomes += campo.first + ", ";
        valores += campo.second + ", ";
        mudancas += campo.first + " = " + campo.second + ", ";
    }
    database.Execute(nova ? "INSERT INTO movimento_financeiro(tipo, id_transferencia, " + nomes + "u_insert, ts_insert) VALUES('T', " + chave + ", " +
        valores + SqlUsuario() + ", " + database.SqlAgora() + ")" :
        "UPDATE movimento_financeiro SET " + mudancas + "u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + entrada);
}

wxString ClassFinanceiro::SqlTipo(const wxString& apelido) const
{
    wxString sql = "CASE " + apelido + ".tipo ";
    for (const auto& tipo : std::vector<std::pair<wxString, wxString>>{ { "P", "Pagamento" }, { "R", "Recebimento" }, { "A", L"Lançamento" },
        { "T", L"Transferência" }, { "I", "Saldo inicial" }, { "J", "Juros" }, { "D", "Desconto" }, { "F", "Tarifa" }, { "B", "Uso do adiantamento" } }) {
        sql += "WHEN '" + tipo.first + "' THEN " + database.Escapar(tipo.second) + " ";
    }
    return sql + "END";
}

wxString ClassFinanceiro::SqlDoSaldo(const wxString& apelido, const wxString& conta)
{
    wxString sql = "FROM movimento_financeiro @ LEFT JOIN carteira_cobranca @k ON @k.id = @.id_carteira WHERE @.u_delete IS NULL AND "
        "@.data_pagto IS NOT NULL AND COALESCE(@k.compoe_caixa, 1) = 1 AND @.id_conta_corrente = ";
    sql.Replace("@", apelido);
    return sql + conta;
}

ClassFinanceiro::Resumo ClassFinanceiro::Resumir(const wxString& conta, const wxString& de, const wxString& ate) const
{
    const wxString antes = "(m.tipo = 'I'" + (de.empty() ? wxString() : " OR m.data_pagto < " + database.Escapar(de)) + ")";
    const auto soma = [](const wxString& condicao) { return "ROUND(COALESCE(SUM(CASE WHEN " + condicao + " THEN m.valor ELSE 0 END), 0), 2)"; };
    const DataSet dados = database.Execute("SELECT " + soma(antes) + ", " + soma("NOT " + antes + " AND m.valor > 0") + ", " +
        soma("NOT " + antes + " AND m.valor < 0") + " " + SqlDoSaldo("m", database.Escapar(conta)) +
        (ate.empty() ? wxString() : " AND m.data_pagto <= " + database.Escapar(ate)));
    Resumo resumo;
    Decimal::Ler(dados.linhas[0][0], resumo.anterior);
    Decimal::Ler(dados.linhas[0][1], resumo.entradas);
    Decimal::Ler(dados.linhas[0][2], resumo.saidas);
    resumo.saidas = -resumo.saidas;
    return resumo;
}
