#include "ClassConciliacao.h"
#include "ClassException.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <algorithm>
#include <set>

static wxString DataNaTela(const wxString& iso)
{
    return DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(iso));
}

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

static Decimal LerDecimal(const wxString& texto)
{
    Decimal valor;
    Decimal::Ler(texto, valor); // vazio e zero
    return valor.Arredondar(2);
}

wxString ClassConciliacao::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

wxString ClassConciliacao::SqlEditado(void) const
{
    return "u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora();
}

wxString ClassConciliacao::Lista(const std::vector<wxString>& ids) const
{
    if (ids.empty()) {
        throw ERPException(L"Escolha antes uma linha da tabela.");
    }
    wxString lista;
    for (const wxString& id : ids) {
        lista += (lista.empty() ? "" : ", ") + database.Escapar(id);
    }
    return "(" + lista + ")";
}

void ClassConciliacao::ConferirAberto(const wxString& conta, const wxString& data) const
{
    const wxString fechada = financeiro.FechadaAte(conta);
    if (!fechada.empty() && data.Left(10) <= fechada) { // em ISO, a ordem do texto e a das datas
        throw ERPException(wxString::Format(L"Esta conta está fechada até %s. Reabra antes o período.", DataNaTela(fechada)));
    }
}

// ---- Arquivo do banco

wxString ClassConciliacao::AvisoDaConta(const wxString& conta, const ExtratoOFX& extrato) const
{
    const DataSet dados = database.Execute("SELECT b.codigo, c.conta, c.conta_digito, c.nome, b.nome FROM conta_corrente c "
        "LEFT JOIN banco b ON b.id = c.id_banco WHERE c.id = " + database.Escapar(conta));
    if (dados.linhas.empty()) {
        return wxEmptyString;
    }
    const auto limpo = [](const wxString& texto) { // sem os sinais e os zeros da frente
        wxString numero;
        for (const wxUniChar letra : texto.Upper()) {
            if (letra.IsAscii() && wxIsalnum(letra) && !(numero.empty() && letra == '0')) {
                numero += letra;
            }
        }
        return numero;
    };
    const std::vector<wxString>& cadastro = dados.linhas[0];
    const wxString banco = limpo(extrato.banco), numero = limpo(extrato.conta), nosso = limpo(cadastro[1]);
    if (!banco.empty() && !limpo(cadastro[0]).empty() && banco != limpo(cadastro[0])) {
        return wxString::Format(L"O arquivo é do banco %s, e a conta \"%s\" é do %s %s.", extrato.banco, cadastro[3], cadastro[0], cadastro[4]);
    }
    // Cada banco escreve a conta de um jeito: com ou sem a agencia e o digito.
    if (!numero.empty() && !nosso.empty() && !numero.Contains(nosso)) {
        return wxString::Format(L"O arquivo é da conta %s, e a conta \"%s\" tem o número %s%s.", extrato.conta, cadastro[3], cadastro[1],
            cadastro[2].empty() ? wxString() : "-" + cadastro[2]);
    }
    return wxEmptyString;
}

ClassConciliacao::Importacao ClassConciliacao::Importar(const wxString& conta, const ExtratoOFX& extrato)
{
    // O codigo da linha nao basta: ha bancos que o repetem no mesmo arquivo. Duas linhas iguais em tudo sao
    // duas, e so entram as que faltam.
    const auto chave = [](const wxString& codigo, const wxString& data, const Decimal& valor, const wxString& historico) {
        return codigo + "|" + data + "|" + valor.Texto(2) + "|" + (codigo.empty() ? historico : wxString());
    };
    const wxString id = database.Escapar(conta);
    const wxString inicio = financeiro.LerSaldoInicial(conta).data, fechada = financeiro.FechadaAte(conta);
    const std::vector<Regra> regras = Regras();
    Importacao total;
    Transacao transacao(database);
    database.Execute("UPDATE conta_corrente SET " + SqlEditado() + " WHERE id = " + id); // uma importacao de cada vez
    std::map<wxString, int> gravadas;
    for (const auto& linha : database.Execute("SELECT codigo, data, valor, historico FROM extrato_bancario WHERE u_delete IS NULL AND "
        "id_conta_corrente = " + id).linhas) {
        gravadas[chave(linha[0], linha[1].Left(10), LerDecimal(linha[2]), linha[3])]++;
    }
    for (const ExtratoOFX::Linha& linha : extrato.linhas) {
        const wxString historico = linha.historico.Left(255), codigo = linha.codigo.Left(100);
        if ((!inicio.empty() && linha.data < inicio) || (!fechada.empty() && linha.data <= fechada)) {
            total.fora++;
            continue;
        }
        int& restam = gravadas[chave(codigo, linha.data, linha.valor, historico)];
        if (restam > 0) {
            restam--;
            total.repetidas++;
            continue;
        }
        const Regra* regra = Procurar(regras, historico);
        const bool ignorar = regra && regra->ignorar;
        database.Execute("INSERT INTO extrato_bancario(id_conta_corrente, data, valor, historico, documento, codigo, ignorada, u_insert, ts_insert) "
            "VALUES(" + id + ", " + database.Escapar(linha.data) + ", " + linha.valor.Texto(2) + ", " + database.Escapar(historico) + ", " +
            database.Escapar(linha.documento.Left(40)) + ", " + database.Escapar(codigo) + ", " + (ignorar ? "1" : "0") + ", " + SqlUsuario() + ", " +
            database.SqlAgora() + ")");
        total.novas++;
        total.ignoradas += ignorar;
    }
    if (!extrato.data_saldo.empty()) {
        GravarSaldo(conta, extrato.data_saldo, extrato.saldo);
    }
    transacao.Confirmar();
    return total;
}

void ClassConciliacao::GravarSaldo(const wxString& conta, const wxString& data, const Decimal& saldo)
{
    const wxString este = " WHERE u_delete IS NULL AND id_conta_corrente = " + database.Escapar(conta) + " AND data = " + database.Escapar(data);
    if (database.Execute("SELECT 1 FROM extrato_saldo" + este).linhas.empty()) {
        database.Execute("INSERT INTO extrato_saldo(id_conta_corrente, data, valor, u_insert, ts_insert) VALUES(" + database.Escapar(conta) + ", " +
            database.Escapar(data) + ", " + saldo.Texto(2) + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
        return;
    }
    database.Execute("UPDATE extrato_saldo SET valor = " + saldo.Texto(2) + ", " + SqlEditado() + este);
}

std::vector<ClassConciliacao::Regra> ClassConciliacao::Regras(void) const
{
    std::vector<Regra> regras;
    for (const auto& linha : database.Execute("SELECT r.texto, r.ignorar, r.id_plano_contas, r.id_centro_custo, r.id_forma_pagamento, p.codigo, p.nome "
        "FROM extrato_classificacao r LEFT JOIN plano_contas p ON p.id = r.id_plano_contas WHERE r.u_delete IS NULL ORDER BY r.id").linhas) {
        regras.push_back({ SemAcentos(linha[0]).Strip(wxString::both), linha[1] == "1", linha[2], linha[3], linha[4], linha[5] + " " + linha[6] });
    }
    // Com duas que servem, vale a mais especifica.
    std::stable_sort(regras.begin(), regras.end(), [](const Regra& a, const Regra& b) { return a.texto.length() > b.texto.length(); });
    return regras;
}

const ClassConciliacao::Regra* ClassConciliacao::Procurar(const std::vector<Regra>& regras, const wxString& historico)
{
    const wxString texto = SemAcentos(historico);
    const auto achada = std::find_if(regras.begin(), regras.end(), [&](const Regra& regra) { return !regra.texto.empty() && texto.Contains(regra.texto); });
    return achada == regras.end() ? nullptr : &*achada;
}

// ---- O que a tela mostra

std::vector<ClassConciliacao::Linha> ClassConciliacao::Linhas(const wxString& conta, Situacao situacao, const wxString& de, const wxString& ate) const
{
    static const wxString LIGADA = "EXISTS(SELECT 1 FROM movimento_financeiro m WHERE m.u_delete IS NULL AND m.id_extrato_bancario = e.id)";
    const wxString filtro = situacao == Situacao::Ignoradas ? wxString("e.ignorada = 1") :
        "e.ignorada = 0 AND " + (situacao == Situacao::Conciliados ? LIGADA : "NOT " + LIGADA);
    const std::vector<Regra> regras = Regras();
    std::vector<Linha> linhas;
    for (const auto& dados : database.Execute("SELECT e.id, e.id_conta_corrente, e.data, e.valor, e.historico, e.documento FROM extrato_bancario e "
        "WHERE e.u_delete IS NULL AND e.id_conta_corrente = " + database.Escapar(conta) + " AND " + filtro +
        (de.empty() ? wxString() : " AND e.data >= " + database.Escapar(de)) + (ate.empty() ? wxString() : " AND e.data <= " + database.Escapar(ate)) +
        wxString::Format(" ORDER BY e.data, e.id LIMIT %d", MAXIMO)).linhas) {
        linhas.push_back({ dados[0], dados[1], dados[2].Left(10), LerDecimal(dados[3]), dados[4], dados[5] });
        const Regra* regra = Procurar(regras, dados[4]);
        if (regra && !regra->ignorar) {
            Linha& linha = linhas.back();
            linha.regra = regra->nome;
            linha.plano = regra->plano;
            linha.centro = regra->centro;
            linha.forma = regra->forma;
        }
    }
    return linhas;
}

std::vector<ClassConciliacao::Movimento> ClassConciliacao::Movimentos(const wxString& conta, bool conciliados, const wxString& de, const wxString& ate,
    bool somar) const
{
    static const std::map<wxString, wxString> TIPOS = { { "P", "Pagamento" }, { "R", "Recebimento" }, { "A", L"Lançamento" }, { "T", L"Transferência" },
        { "J", "Juros" }, { "D", "Desconto" }, { "F", "Tarifa" } };
    const wxString data = conciliados ? "m.data_conciliacao" : "m.data_pagto";
    std::vector<Movimento> movimentos;
    std::map<wxString, size_t> posicoes; // do pagamento de cada juros, desconto e tarifa
    // O pagamento antes dos ajustes dele.
    for (const auto& linha : database.Execute("SELECT m.id, m.data_pagto, m.data_conciliacao, m.id_extrato_bancario, m.tipo, m.id_pessoa, "
        "COALESCE(c.nome, p.nome), COALESCE(NULLIF(m.historico_pagto, ''), m.historico), COALESCE(NULLIF(m.documento_pagto, ''), m.documento), m.valor, "
        "m.id_titulo FROM movimento_financeiro m LEFT JOIN pessoa p ON p.id = m.id_pessoa "
        "LEFT JOIN movimento_financeiro s ON s.id = m.id_transferencia "
        "LEFT JOIN conta_corrente c ON c.id = CASE WHEN m.tipo = 'T' THEN COALESCE(s.id_conta_corrente, m.id_conta_destino) END "
        "WHERE m.id IN (SELECT x.id " + ClassFinanceiro::SqlDoSaldo("x", database.Escapar(conta)) + " AND x.tipo <> 'I') AND m.data_conciliacao IS " +
        (conciliados ? "NOT NULL" : "NULL") + (de.empty() ? wxString() : " AND " + data + " >= " + database.Escapar(de)) +
        (ate.empty() ? wxString() : " AND " + data + " <= " + database.Escapar(ate)) +
        wxString::Format(" ORDER BY %s, COALESCE(m.id_titulo, m.id), m.id LIMIT %d", data, MAXIMO)).linhas) {
        const Decimal valor = LerDecimal(linha[9]);
        const wxString grupo = (linha[10].empty() ? linha[0] : linha[10]) + "|" + linha[3] + "|" + linha[1] + "|" + linha[2];
        const auto achado = posicoes.find(grupo);
        if (somar && achado != posicoes.end()) {
            Movimento& dono = movimentos[achado->second];
            dono.ids.push_back(linha[0]);
            dono.valor += valor;
            continue;
        }
        posicoes[grupo] = movimentos.size();
        const auto tipo = TIPOS.find(linha[4]);
        movimentos.push_back({ { linha[0] }, linha[1].Left(10), linha[2].Left(10), linha[3], tipo == TIPOS.end() ? linha[4] : tipo->second, linha[5], linha[6],
            linha[7], linha[8], valor });
    }
    return movimentos;
}

std::map<size_t, std::vector<size_t>> ClassConciliacao::Sugerir(const std::vector<Linha>& linhas, const std::vector<Movimento>& movimentos)
{
    // O banco costuma mostrar no mesmo dia ou depois. Antes, so se a pessoa lancou com a data errada.
    static const int ANTES = 10, DEPOIS = 3;
    std::map<size_t, std::vector<size_t>> pares;
    std::set<size_t> usados;
    const auto dias_de = [](const auto& itens) { // desde uma data qualquer
        std::vector<int> dias;
        for (const auto& item : itens) {
            dias.push_back(static_cast<int>(DateTextCtrl::DataDoJson(item.data).GetModifiedJulianDayNumber()));
        }
        return dias;
    };
    const std::vector<int> dias_linhas = dias_de(linhas), dias_movimentos = dias_de(movimentos);
    const auto distancia = [&](size_t linha, size_t movimento) { // -1 se longe demais
        const int dias = dias_linhas[linha] - dias_movimentos[movimento];
        return dias > ANTES || dias < -DEPOIS ? -1 : dias < 0 ? 1 - 2 * dias : 2 * dias; // empatados, o de antes
    };
    const auto mesmo_documento = [&](size_t linha, size_t movimento) {
        return !linhas[linha].documento.empty() && linhas[linha].documento == movimentos[movimento].documento;
    };
    std::multimap<wxString, size_t> por_valor;
    for (size_t i = 0; i < movimentos.size(); i++) {
        por_valor.insert({ movimentos[i].valor.Texto(2), i });
    }
    struct Par { bool documento; int distancia; size_t linha, movimento; };
    std::vector<Par> possiveis;
    for (size_t i = 0; i < linhas.size(); i++) {
        const auto iguais = por_valor.equal_range(linhas[i].valor.Texto(2));
        for (auto item = iguais.first; item != iguais.second; ++item) {
            const int dias = distancia(i, item->second);
            if (dias >= 0) {
                possiveis.push_back({ mesmo_documento(i, item->second), dias, i, item->second });
            }
        }
    }
    std::stable_sort(possiveis.begin(), possiveis.end(), [](const Par& a, const Par& b) {
        return a.documento != b.documento ? a.documento : a.distancia < b.distancia;
    });
    for (const Par& par : possiveis) { // os mais parecidos escolhem antes
        if (pares.count(par.linha) == 0 && usados.insert(par.movimento).second) {
            pares[par.linha] = { par.movimento };
        }
    }
    // Um valor so no banco para varias contas: as da mesma pessoa no mesmo dia, ou as do mesmo documento.
    std::map<wxString, std::vector<size_t>> grupos;
    for (size_t i = 0; i < movimentos.size(); i++) {
        const Movimento& movimento = movimentos[i];
        if (usados.count(i) == 0 && !movimento.id_pessoa.empty()) {
            grupos["p" + movimento.data + movimento.id_pessoa].push_back(i);
        }
        if (usados.count(i) == 0 && !movimento.documento.empty()) {
            grupos["d" + movimento.data + movimento.documento].push_back(i);
        }
    }
    for (size_t i = 0; i < linhas.size(); i++) {
        for (const auto& grupo : grupos) {
            if (pares.count(i) > 0 || grupo.second.size() < 2 || distancia(i, grupo.second[0]) < 0) {
                continue;
            }
            Decimal soma;
            bool livres = true;
            for (const size_t movimento : grupo.second) {
                soma += movimentos[movimento].valor;
                livres = livres && usados.count(movimento) == 0;
            }
            if (livres && soma == linhas[i].valor) {
                pares[i] = grupo.second;
                usados.insert(grupo.second.begin(), grupo.second.end());
            }
        }
    }
    return pares;
}

Decimal ClassConciliacao::SaldoConciliado(const wxString& conta, const wxString& ate) const
{
    return LerDecimal(database.Execute("SELECT ROUND(COALESCE(SUM(m.valor), 0), 2) " + ClassFinanceiro::SqlDoSaldo("m", database.Escapar(conta)) +
        " AND m.data_conciliacao IS NOT NULL" + (ate.empty() ? wxString() : " AND m.data_conciliacao <= " + database.Escapar(ate))).linhas[0][0]);
}

ClassFinanceiro::SaldoInicial ClassConciliacao::SaldoDoBanco(const wxString& conta, const wxString& ate) const
{
    const DataSet dados = database.Execute("SELECT data, valor FROM extrato_saldo WHERE u_delete IS NULL AND id_conta_corrente = " + database.Escapar(conta) +
        (ate.empty() ? wxString() : " AND data <= " + database.Escapar(ate)) + " ORDER BY data DESC, id DESC LIMIT 1");
    ClassFinanceiro::SaldoInicial saldo;
    if (!dados.linhas.empty()) {
        saldo.data = dados.linhas[0][0].Left(10);
        saldo.valor = LerDecimal(dados.linhas[0][1]);
    }
    return saldo;
}

// ---- Conciliar

ClassConciliacao::Linha ClassConciliacao::LerLinha(const wxString& id) const
{
    const wxString chave = database.Escapar(id);
    database.Execute("UPDATE extrato_bancario SET " + SqlEditado() + " WHERE id = " + chave); // prende o registro
    const DataSet dados = database.Execute("SELECT id, id_conta_corrente, data, valor, historico, documento FROM extrato_bancario WHERE u_delete IS NULL AND "
        "ignorada = 0 AND id = " + chave + " AND NOT EXISTS(SELECT 1 FROM movimento_financeiro m WHERE m.u_delete IS NULL AND m.id_extrato_bancario = " +
        chave + ")");
    if (dados.linhas.empty()) {
        throw ERPException(L"Esta linha do extrato já foi conciliada, ignorada ou excluída. Atualize a tela.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    ConferirAberto(linha[1], linha[2]);
    return { linha[0], linha[1], linha[2].Left(10), LerDecimal(linha[3]), linha[4], linha[5] };
}

int ClassConciliacao::PagosDepois(const Linha& linha, const std::vector<wxString>& ids) const
{
    long total = 0;
    database.Execute("SELECT COUNT(*) FROM movimento_financeiro WHERE data_pagto > " + database.Escapar(linha.data) + " AND id IN " + Lista(ids)).linhas[0][0]
        .ToLong(&total);
    return static_cast<int>(total);
}

void ClassConciliacao::Conciliar(const wxString& linha, const std::vector<wxString>& ids, bool acertar)
{
    Transacao transacao(database);
    Ligar(linha, ids, acertar);
    transacao.Confirmar();
}

void ClassConciliacao::Ligar(const wxString& id, const std::vector<wxString>& ids, bool acertar)
{
    const Linha linha = LerLinha(id);
    const wxString lista = Lista(ids);
    database.Execute("UPDATE movimento_financeiro SET " + SqlEditado() + " WHERE id IN " + lista);
    const DataSet dados = database.Execute("SELECT m.id, m.valor, m.data_pagto " + ClassFinanceiro::SqlDoSaldo("m", database.Escapar(linha.conta)) +
        " AND m.data_conciliacao IS NULL AND m.id IN " + lista);
    if (dados.linhas.size() != std::set<wxString>(ids.begin(), ids.end()).size()) {
        throw ERPException(L"Um destes lançamentos não é desta conta corrente, mudou ou já foi conciliado. Atualize a tela.");
    }
    Decimal soma;
    for (const auto& movimento : dados.linhas) {
        soma += LerDecimal(movimento[1]);
    }
    if (soma != linha.valor) {
        throw ERPException(wxString::Format(L"O valor no banco é %s, e o dos lançamentos escolhidos é %s. Os dois precisam ser iguais.",
            Dinheiro(linha.valor), Dinheiro(soma)));
    }
    for (const auto& movimento : dados.linhas) {
        if (movimento[2].Left(10) > linha.data) {
            if (!acertar) {
                throw ERPException(wxString::Format(L"O lançamento %s é de %s, e o banco mostra em %s. Acerte a data dele.", movimento[0],
                    DataNaTela(movimento[2]), DataNaTela(linha.data)));
            }
            AcertarData(movimento[0], linha.data);
        }
    }
    database.Execute("UPDATE movimento_financeiro SET data_conciliacao = " + database.Escapar(linha.data) + ", id_extrato_bancario = " + linha.id +
        " WHERE id IN " + lista);
}

// Os juros, o desconto e a tarifa acompanham o pagamento, e a outra ponta, a transferencia.
void ClassConciliacao::AcertarData(const wxString& id, const wxString& data)
{
    const wxString chave = database.Escapar(id);
    const DataSet dados = database.Execute("SELECT m.id, m.id_conta_corrente, m.data_conciliacao FROM movimento_financeiro m, movimento_financeiro x WHERE x.id = " +
        chave + " AND m.u_delete IS NULL AND (m.id = x.id OR m.id_titulo = x.id OR m.id_transferencia = x.id OR m.id = x.id_transferencia)");
    std::vector<wxString> ids;
    for (const auto& linha : dados.linhas) {
        if (!linha[2].empty()) {
            throw ERPException(wxString::Format(L"O lançamento %s é de depois da linha do banco, e a data dele não pode mudar porque o %s já está conciliado.",
                id, linha[0]));
        }
        financeiro.ConferirPeriodo(linha[1], data, "");
        ids.push_back(linha[0]);
    }
    const wxString dia = database.Escapar(data);
    database.Execute("UPDATE movimento_financeiro SET data_pagto = " + dia + " WHERE id IN " + Lista(ids));
    // Nos que nao sao contas a pagar ou a receber, as outras datas sao a do pagamento.
    database.Execute("UPDATE movimento_financeiro SET data_emissao = " + dia + ", data_vencimento = " + dia + ", data_prevista = " + dia +
        " WHERE tipo NOT IN ('P', 'R') AND id IN " + Lista(ids));
}

std::vector<wxString> ClassConciliacao::ComAjustes(const std::vector<wxString>& pagamentos) const
{
    const wxString lista = Lista(pagamentos);
    std::vector<wxString> ids;
    for (const auto& linha : database.Execute("SELECT id FROM movimento_financeiro WHERE u_delete IS NULL AND (id IN " + lista + " OR id_titulo IN " + lista +
        ") ORDER BY id").linhas) {
        ids.push_back(linha[0]);
    }
    return ids;
}

void ClassConciliacao::ConciliarSemExtrato(const std::vector<wxString>& ids, const wxString& data)
{
    const wxString lista = Lista(ids);
    if (!data.empty() && data > wxString(wxDateTime::Today().FormatISODate())) {
        throw ERPException(L"O dia em que apareceu no banco não pode ser depois de hoje.");
    }
    Transacao transacao(database);
    database.Execute("UPDATE movimento_financeiro SET " + SqlEditado() + " WHERE id IN " + lista);
    const DataSet dados = database.Execute("SELECT id, id_conta_corrente, data_pagto FROM movimento_financeiro WHERE u_delete IS NULL AND data_pagto IS NOT NULL "
        "AND data_conciliacao IS NULL AND id IN " + lista);
    if (dados.linhas.size() != std::set<wxString>(ids.begin(), ids.end()).size()) {
        throw ERPException(L"Um destes lançamentos mudou ou já foi conciliado. Atualize a tela.");
    }
    for (const auto& linha : dados.linhas) {
        const wxString pago = linha[2].Left(10);
        if (!data.empty() && data < pago) {
            throw ERPException(wxString::Format(L"O lançamento %s é de %s, e não pode aparecer no banco antes disso.", linha[0], DataNaTela(pago)));
        }
        if (pago > wxString(wxDateTime::Today().FormatISODate())) {
            throw ERPException(wxString::Format(L"O lançamento %s é de %s, que ainda não chegou.", linha[0], DataNaTela(pago)));
        }
        ConferirAberto(linha[1], data.empty() ? pago : data);
    }
    database.Execute("UPDATE movimento_financeiro SET data_conciliacao = " + (data.empty() ? wxString("data_pagto") : database.Escapar(data)) +
        " WHERE id IN " + lista);
    transacao.Confirmar();
}

void ClassConciliacao::Desfazer(const std::vector<wxString>& ids)
{
    const wxString lista = Lista(ids);
    Transacao transacao(database);
    const DataSet dados = database.Execute("SELECT id, tipo, id_conta_corrente, data_conciliacao FROM movimento_financeiro WHERE u_delete IS NULL AND "
        "data_conciliacao IS NOT NULL AND (id IN " + lista + " OR id_extrato_bancario IN (SELECT id_extrato_bancario FROM (SELECT id_extrato_bancario FROM "
        "movimento_financeiro WHERE id_extrato_bancario IS NOT NULL AND id IN " + lista + ") j))");
    std::vector<wxString> todos;
    for (const auto& linha : dados.linhas) {
        if (linha[1] == "I") {
            throw ERPException(L"O saldo inicial é sempre conciliado. Para mudar, use o cadastro da conta corrente.");
        }
        ConferirAberto(linha[2], linha[3]);
        todos.push_back(linha[0]);
    }
    if (todos.empty()) {
        throw ERPException(L"Estes lançamentos não estão mais conciliados. Atualize a tela.");
    }
    database.Execute("UPDATE movimento_financeiro SET data_conciliacao = NULL, id_extrato_bancario = NULL, " + SqlEditado() + " WHERE id IN " + Lista(todos));
    transacao.Confirmar();
}

void ClassConciliacao::Ignorar(const std::vector<wxString>& linhas, bool ignorar)
{
    const wxString lista = Lista(linhas);
    Transacao transacao(database);
    if (!ignorar) {
        for (const auto& linha : database.Execute("SELECT id_conta_corrente, data FROM extrato_bancario WHERE id IN " + lista).linhas) {
            ConferirAberto(linha[0], linha[1]);
        }
    }
    else {
        for (const wxString& linha : linhas) {
            LerLinha(linha);
        }
    }
    database.Execute("UPDATE extrato_bancario SET ignorada = " + wxString(ignorar ? "1" : "0") + ", " + SqlEditado() + " WHERE u_delete IS NULL AND id IN " + lista);
    transacao.Confirmar();
}

void ClassConciliacao::ExcluirLinhas(const std::vector<wxString>& linhas)
{
    const wxString lista = Lista(linhas);
    Transacao transacao(database);
    for (const wxString& linha : linhas) {
        LerLinha(linha);
    }
    database.Execute("UPDATE extrato_bancario SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE id IN " + lista);
    transacao.Confirmar();
}

wxString ClassConciliacao::EmpresaDaConta(const wxString& conta) const
{
    DataSet dados = database.Execute("SELECT id_empresa FROM conta_corrente_empresa WHERE u_delete IS NULL AND id_conta_corrente = " + database.Escapar(conta));
    if (dados.linhas.empty()) { // a conta e de todas
        dados = database.Execute("SELECT id_pessoa FROM empresa WHERE u_delete IS NULL LIMIT 2");
    }
    return dados.linhas.size() == 1 ? dados.linhas[0][0] : wxString();
}

int ClassConciliacao::LancarPelasRegras(const std::vector<wxString>& linhas)
{
    const std::vector<Regra> regras = Regras();
    const auto numero = [](const wxString& id) { return id.empty() ? wxString("NULL") : id; };
    int total = 0;
    Transacao transacao(database);
    for (const wxString& id : linhas) {
        const Linha linha = LerLinha(id);
        const Regra* regra = Procurar(regras, linha.historico);
        if (!regra || regra->ignorar) {
            continue;
        }
        const wxString empresa = EmpresaDaConta(linha.conta);
        if (empresa.empty()) {
            throw ERPException(L"Mais de uma empresa pode usar esta conta corrente. Lance uma linha de cada vez, no botão Lançar avulso, para escolher a empresa.");
        }
        financeiro.ConferirConta(linha.conta, empresa, "");
        financeiro.ConferirPlano(regra->plano, "");
        financeiro.ConferirPeriodo(linha.conta, linha.data, "");
        const wxString dia = database.Escapar(linha.data);
        database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, data_vencimento, data_prevista, data_pagto, id_empresa, id_conta_corrente, "
            "id_forma_pagamento, id_plano_contas, id_centro_custo, documento, historico, u_insert, ts_insert) VALUES('A', " + linha.valor.Texto(2) + ", " + dia +
            ", " + dia + ", " + dia + ", " + dia + ", " + empresa + ", " + linha.conta + ", " + numero(regra->forma) + ", " + numero(regra->plano) + ", " +
            numero(regra->centro) + ", " + database.Escapar(linha.documento) + ", " + database.Escapar(linha.historico) + ", " + SqlUsuario() + ", " +
            database.SqlAgora() + ")");
        Ligar(id, { wxString::Format("%lld", database.UltimoId()) });
        total++;
    }
    if (total == 0) {
        throw ERPException(L"Nenhuma das linhas escolhidas tem uma regra. As regras ficam em Cadastros > Financeiro > Regras do extrato.");
    }
    transacao.Confirmar();
    return total;
}

// ---- Periodo fechado

int ClassConciliacao::Pendentes(const wxString& conta, const wxString& ate) const
{
    long total = 0;
    database.Execute("SELECT COUNT(*) " + ClassFinanceiro::SqlDoSaldo("m", database.Escapar(conta)) + " AND m.data_conciliacao IS NULL AND m.data_pagto <= " +
        database.Escapar(ate)).linhas[0][0].ToLong(&total);
    return static_cast<int>(total);
}

void ClassConciliacao::Fechar(const wxString& conta, const wxString& data, const Decimal& saldo)
{
    if (data.empty()) {
        throw ERPException(L"Informe até que dia a conta vai ser fechada.");
    }
    if (data > wxString(wxDateTime::Today().FormatISODate())) {
        throw ERPException(L"A conta não pode ser fechada até um dia que ainda não chegou.");
    }
    Transacao transacao(database);
    database.Execute("UPDATE conta_corrente SET " + SqlEditado() + " WHERE id = " + database.Escapar(conta));
    ConferirAberto(conta, data);
    if (!Linhas(conta, Situacao::AConciliar, wxEmptyString, data).empty()) {
        throw ERPException(wxString::Format(L"Há linhas do extrato até %s sem conciliar. Concilie, lance ou ignore antes de fechar.", DataNaTela(data)));
    }
    const Decimal conciliado = SaldoConciliado(conta, data);
    if (conciliado != saldo) {
        throw ERPException(wxString::Format(L"Em %s, o saldo conciliado é %s, e o do banco é %s. Os dois precisam ser iguais para fechar.",
            DataNaTela(data), Dinheiro(conciliado), Dinheiro(saldo)));
    }
    GravarSaldo(conta, data, saldo);
    database.Execute("UPDATE conta_corrente SET fechada_ate = " + database.Escapar(data) + " WHERE id = " + database.Escapar(conta));
    transacao.Confirmar();
}

void ClassConciliacao::Reabrir(const wxString& conta, const wxString& data)
{
    const wxString fechada = financeiro.FechadaAte(conta);
    if (fechada.empty()) {
        throw ERPException(L"Esta conta não está fechada.");
    }
    if (!data.empty() && data >= fechada) {
        throw ERPException(wxString::Format(L"A conta está fechada até %s. Para reabrir, escolha um dia antes desse.", DataNaTela(fechada)));
    }
    database.Execute("UPDATE conta_corrente SET fechada_ate = " + (data.empty() ? wxString("NULL") : database.Escapar(data)) + ", " + SqlEditado() +
        " WHERE id = " + database.Escapar(conta));
}
