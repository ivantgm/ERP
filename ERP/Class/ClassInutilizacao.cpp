#include "ClassInutilizacao.h"
#include "ClassSefaz.h"
#include "ClassXmlNFe.h"
#include <algorithm>
#include <iterator>
#include <tuple>

static long Numero(const wxString& texto)
{
    long numero = 0;
    texto.ToLong(&numero);
    return numero;
}

static wxString Texto(long numero)
{
    return wxString::Format("%ld", numero);
}

// ---- Textos e prazo

wxString ClassInutilizacao::Faixa::Texto(void) const
{
    return (primeiro == ultimo ? wxString::Format(L"número %ld", primeiro) : wxString::Format(L"números de %ld a %ld", primeiro, ultimo)) +
        (modelo == "65" ? " da NFC-e" : " da NF-e") + L", série " + serie;
}

wxString ClassInutilizacao::Nome(Causa causa)
{
    switch (causa) {
    case Causa::Excluida: return L"A nota foi excluída";
    case Causa::Abandonado: return L"A nota passou a usar outro número";
    case Causa::Pendente: return L"Em uma nota que ainda pode ser emitida";
    default: return L"Nenhuma nota do ERP tem este número";
    }
}

wxDateTime ClassInutilizacao::Prazo(const wxString& desde)
{
    wxDateTime prazo;
    if (!prazo.ParseISODate(desde.Left(10))) {
        return wxInvalidDateTime;
    }
    prazo.SetDay(1);
    return (prazo + wxDateSpan::Month()).SetDay(10);
}

bool ClassInutilizacao::Dispensa(const wxString& uf)
{
    return uf == "AC" || uf == "BA" || uf == "SP";
}

// ---- Trechos

void ClassInutilizacao::Juntar(std::vector<Trecho>& trechos)
{
    std::sort(trechos.begin(), trechos.end(), [](const Trecho& a, const Trecho& b) { return a.primeiro < b.primeiro; });
    std::vector<Trecho> juntos;
    for (const Trecho& trecho : trechos) {
        if (!juntos.empty() && trecho.primeiro <= juntos.back().ultimo + 1) {
            juntos.back().ultimo = std::max(juntos.back().ultimo, trecho.ultimo);
        }
        else {
            juntos.push_back(trecho);
        }
    }
    trechos = std::move(juntos);
}

// As partes de "trecho" que nenhum dos ocupados tem. Eles ja passaram por Juntar().
std::vector<ClassInutilizacao::Trecho> ClassInutilizacao::Livres(const Trecho& trecho, const std::vector<Trecho>& ocupados)
{
    std::vector<Trecho> livres;
    long proximo = trecho.primeiro;
    auto ocupado = std::lower_bound(ocupados.begin(), ocupados.end(), proximo, [](const Trecho& um, long numero) { return um.ultimo < numero; });
    for (; ocupado != ocupados.end() && ocupado->primeiro <= trecho.ultimo; ++ocupado) {
        if (ocupado->primeiro > proximo) {
            livres.push_back({ proximo, ocupado->primeiro - 1 });
        }
        proximo = ocupado->ultimo + 1;
    }
    if (proximo <= trecho.ultimo) {
        livres.push_back({ proximo, trecho.ultimo });
    }
    return livres;
}

void ClassInutilizacao::Serie::Conhecer(long primeiro, long ultimo)
{
    menor = menor ? std::min(menor, primeiro) : primeiro;
    maior = std::max(maior, ultimo);
}

// ---- Procura

wxString ClassInutilizacao::Ambiente(const wxString& empresa) const
{
    const DataSet dados = database.Execute("SELECT homologacao FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    if (dados.linhas.empty()) {
        throw ERPException(L"A empresa não foi encontrada.");
    }
    return dados.linhas[0][0] == "1" ? "2" : "1";
}

ClassInutilizacao::Series ClassInutilizacao::Ler(const wxString& empresa) const
{
    const wxString da_empresa = " WHERE id_empresa = " + database.Escapar(empresa) + " AND ambiente = " + Ambiente(empresa);
    Series series;
    // Tambem as excluidas: o numero delas nao volta a ser usado.
    for (const std::vector<wxString>& linha : database.Execute("SELECT modelo, serie, numero, situacao, forma_emissao, data_emissao, chave, "
            "CASE WHEN u_delete IS NULL THEN 0 ELSE 1 END FROM nota_fiscal" + da_empresa + " AND serie IS NOT NULL AND numero IS NOT NULL").linhas) {
        // Na nota rejeitada, o modelo pode ter sido trocado depois. O da chave e o que pegou o numero.
        const wxString modelo = linha[6].length() == 44 ? linha[6].Mid(20, 2) : linha[0];
        const long numero = Numero(linha[2]);
        Serie& serie = series[{ Numero(modelo), Numero(linha[1]) }];
        const wxString data = linha[5].Left(10);
        serie.Conhecer(numero, numero);
        serie.datas.push_back({ numero, data });
        const bool excluida = linha[7] == "1";
        if ((linha[3] == "R" || linha[3] == "J") && linha[4] != "9") { // a emitida em contingencia esta com o cliente
            serie.soltos.push_back({ modelo, linha[1], numero, numero, excluida ? Causa::Excluida : Causa::Pendente, data });
        }
        else {
            serie.usados.push_back({ numero, numero });
        }
    }
    for (const std::vector<wxString>& linha : database.Execute("SELECT modelo, serie, numero_inicial, numero_final, situacao, ts_registro FROM "
            "nota_fiscal_inutilizacao" + da_empresa + " AND u_delete IS NULL").linhas) {
        const long primeiro = Numero(linha[2]), ultimo = Numero(linha[3]);
        Serie& serie = series[{ Numero(linha[0]), Numero(linha[1]) }];
        if (wxString(RESOLVIDAS).Contains("'" + linha[4] + "'")) {
            serie.usados.push_back({ primeiro, ultimo });
            serie.resolvidos.push_back({ primeiro, ultimo });
        }
        else if (linha[4] == SEM_USO) {
            serie.Conhecer(primeiro, ultimo);
            serie.soltos.push_back({ linha[0], linha[1], primeiro, ultimo, Causa::Abandonado, linha[5].Left(10) });
        }
    }
    for (const std::vector<wxString>& linha : database.Execute("SELECT 55, COALESCE(serie_nfe, 1), numero_ult_nfe FROM empresa WHERE id_pessoa = " +
            database.Escapar(empresa) + " UNION ALL SELECT 65, COALESCE(serie_nfce, 1), numero_ult_nfce FROM empresa WHERE id_pessoa = " +
            database.Escapar(empresa)).linhas) {
        Serie& serie = series[{ Numero(linha[0]), Numero(linha[1]) }];
        serie.maior = std::max(serie.maior, Numero(linha[2]));
    }
    for (auto& par : series) {
        Serie& serie = par.second;
        Juntar(serie.usados);
        Juntar(serie.resolvidos);
        std::sort(serie.datas.begin(), serie.datas.end());
    }
    return series;
}

std::vector<ClassInutilizacao::Faixa> ClassInutilizacao::Procurar(const wxString& empresa) const
{
    std::vector<Faixa> todas;
    for (const auto& par : Ler(empresa)) {
        const Serie& serie = par.second;
        if (!serie.menor) { // o ERP ainda nao usou
            continue;
        }
        std::vector<Faixa> faixas;
        std::vector<Trecho> conhecidos = serie.usados;
        for (const Faixa& solto : serie.soltos) {
            conhecidos.push_back({ solto.primeiro, solto.ultimo });
            for (const Trecho& livre : Livres({ solto.primeiro, solto.ultimo }, serie.usados)) {
                faixas.push_back({ solto.modelo, solto.serie, livre.primeiro, livre.ultimo, solto.causa, solto.desde });
            }
        }
        Juntar(conhecidos);
        for (const Trecho& pulado : Livres({ serie.menor, serie.maior }, conhecidos)) {
            // A falta comeca quando a nota de depois e emitida. Sem ela, vale a de antes.
            const auto depois = std::lower_bound(serie.datas.begin(), serie.datas.end(), std::make_pair(pulado.ultimo, wxString()));
            const wxString desde = depois != serie.datas.end() ? depois->second : serie.datas.empty() ? wxString() : serie.datas.back().second;
            faixas.push_back({ Texto(par.first.first), Texto(par.first.second), pulado.primeiro, pulado.ultimo, Causa::Pulado, desde });
        }
        std::sort(faixas.begin(), faixas.end(), [](const Faixa& a, const Faixa& b) {
            return std::tie(a.primeiro, a.causa) < std::tie(b.primeiro, b.causa);
        });
        const size_t comeco = todas.size();
        for (const Faixa& faixa : faixas) { // os seguidos, com a mesma causa e do mesmo mes, em uma linha so
            Faixa* anterior = todas.size() > comeco ? &todas.back() : nullptr;
            if (anterior && faixa.primeiro <= anterior->ultimo) { // o numero de duas notas
                continue;
            }
            if (anterior && faixa.primeiro == anterior->ultimo + 1 && faixa.causa == anterior->causa && faixa.desde.Left(7) == anterior->desde.Left(7)) {
                anterior->ultimo = faixa.ultimo;
            }
            else {
                todas.push_back(faixa);
            }
        }
    }
    return todas;
}

// ---- Registro

void ClassInutilizacao::Conferir(const Series& series, const Faixa& faixa) const
{
    if (faixa.modelo != "55" && faixa.modelo != "65") {
        throw ERPException(L"Escolha o modelo, NF-e ou NFC-e.");
    }
    long da_serie = -1;
    if (!faixa.serie.ToLong(&da_serie) || da_serie < 0 || da_serie > 999) {
        throw ERPException(L"A série precisa ser de 0 a 999.");
    }
    if (faixa.primeiro < 1 || faixa.ultimo > MAIOR_NUMERO) {
        throw ERPException(L"Os números precisam ser de 1 a 999999999.");
    }
    if (faixa.primeiro > faixa.ultimo) {
        throw ERPException(L"O primeiro número é maior que o último.");
    }
    const auto achada = series.find({ Numero(faixa.modelo), da_serie });
    const long maior = achada == series.end() ? 0 : achada->second.maior;
    if (faixa.ultimo > maior) {
        const wxString qual = (faixa.modelo == "65" ? "NFC-e" : "NF-e") + wxString::Format(L", série %ld", da_serie);
        throw ERPException(maior ? wxString::Format(L"O último número da %s, é o %ld. Os de depois dele ainda vão ser usados.", qual, maior) :
            wxString::Format(L"O ERP ainda não usou nenhum número da %s.", qual));
    }
    const Serie& serie = achada->second;
    const auto tem = [](const Trecho& trecho, const std::vector<Trecho>& ocupados) { // o primeiro que cruza; 0 se nenhum
        for (const Trecho& ocupado : ocupados) {
            if (ocupado.primeiro <= trecho.ultimo && ocupado.ultimo >= trecho.primeiro) {
                return std::max(ocupado.primeiro, trecho.primeiro);
            }
        }
        return 0L;
    };
    const Trecho trecho = { faixa.primeiro, faixa.ultimo };
    if (const long numero = tem(trecho, serie.resolvidos)) {
        throw ERPException(wxString::Format(L"O número %ld já está em uma faixa registrada.", numero));
    }
    if (const long numero = tem(trecho, serie.usados)) {
        throw ERPException(wxString::Format(L"O número %ld está em uma nota que já foi enviada para a Sefaz ou entregue ao cliente.", numero));
    }
    for (const Faixa& solto : serie.soltos) {
        if (solto.causa == Causa::Pendente && solto.primeiro <= faixa.ultimo && solto.ultimo >= faixa.primeiro) {
            throw ERPException(wxString::Format(L"O número %ld está em uma nota que ainda pode ser emitida. Se ela não vai ser usada, exclua antes, em "
                L"Operações > Fiscais > Notas fiscais.", solto.primeiro));
        }
    }
}

void ClassInutilizacao::Registrar(const wxString& empresa, const std::vector<Faixa>& faixas, const wxString& situacao, const wxString& digitado)
{
    const wxString motivo = ClassXmlNFe::Limpar(digitado), uf = ClassSefaz::LerUF(database, empresa);
    if (motivo.length() < MINIMO || motivo.length() > MAXIMO) {
        throw ERPException(wxString::Format(L"O motivo precisa ter de %zu a %zu letras, e tem %zu.", MINIMO, MAXIMO, motivo.length()));
    }
    if (situacao != USADO_FORA && situacao != CONTROLE_INTERNO) {
        throw ERPException(L"Escolha o que aconteceu com os números.");
    }
    if (situacao == CONTROLE_INTERNO && !Dispensa(uf)) {
        throw ERPException(wxString::Format(L"A Sefaz de %s precisa ser avisada dos números sem uso, e só o controle interno não basta. "
            L"O ERP ainda não envia esse pedido.", uf));
    }
    Transacao transacao(database);
    // Como em ClassEmissorNFe::Numerar(): ninguem pega um numero enquanto este e conferido.
    database.Execute("UPDATE empresa SET numero_ult_nfe = COALESCE(numero_ult_nfe, 0) + 0 WHERE id_pessoa = " + database.Escapar(empresa));
    const wxString ambiente = Ambiente(empresa);
    for (const Faixa& faixa : faixas) {
        Conferir(Ler(empresa), faixa); // de novo a cada uma: elas podem se cruzar
        Inserir(database, { empresa, faixa.modelo, ambiente, faixa.serie }, uf, faixa.primeiro, faixa.ultimo, situacao, motivo, 0, wxString());
    }
    transacao.Confirmar();
}

void ClassInutilizacao::Excluir(const std::vector<wxString>& ids)
{
    Transacao transacao(database);
    for (const wxString& id : ids) {
        if (database.Execute("UPDATE nota_fiscal_inutilizacao SET u_delete = " + wxString::Format("%lld", database.Usuario()) + ", ts_delete = " +
                database.SqlAgora() + " WHERE u_delete IS NULL AND situacao IN ('C', 'F') AND id = " + database.Escapar(id)).linhas_afetadas != 1) {
            throw ERPException(L"Este registro não pode ser excluído, ou já foi. Pesquise de novo.");
        }
    }
    transacao.Confirmar();
}

void ClassInutilizacao::Inserir(ClassDatabase& database, const Numeracao& numeracao, const wxString& uf, long primeiro, long ultimo, const wxString& situacao,
    const wxString& justificativa, int cstat, const wxString& motivo)
{
    const auto texto = [&](const wxString& valor) { return valor.empty() ? wxString("NULL") : database.Escapar(valor.Left(MAXIMO)); };
    const wxString usuario = database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
    database.Execute("INSERT INTO nota_fiscal_inutilizacao(id_empresa, modelo, ambiente, serie, uf, numero_inicial, numero_final, situacao, justificativa, "
        "cstat, motivo, ts_registro, u_insert, ts_insert) VALUES(" + database.Escapar(numeracao.empresa) + ", " + database.Escapar(numeracao.modelo) + ", " +
        database.Escapar(numeracao.ambiente) + ", " + database.Escapar(numeracao.serie) + ", " + texto(uf) + ", " + Texto(primeiro) + ", " + Texto(ultimo) +
        ", '" + situacao + "', " + texto(justificativa) + ", " + (cstat ? wxString::Format("%d", cstat) : wxString("NULL")) + ", " + texto(motivo) + ", " +
        database.SqlAgora() + ", " + usuario + ", " + database.SqlAgora() + ")");
}

// ---- Para quem numera as notas

long ClassInutilizacao::Resolvido(ClassDatabase& database, const Numeracao& numeracao, long numero)
{
    const DataSet dados = database.Execute("SELECT MAX(numero_final) FROM nota_fiscal_inutilizacao WHERE u_delete IS NULL AND situacao IN " +
        wxString(RESOLVIDAS) + " AND id_empresa = " + database.Escapar(numeracao.empresa) + " AND modelo = " + database.Escapar(numeracao.modelo) +
        " AND ambiente = " + database.Escapar(numeracao.ambiente) + " AND serie = " + database.Escapar(numeracao.serie) + " AND numero_inicial <= " +
        Texto(numero) + " AND numero_final >= " + Texto(numero));
    return dados.linhas.empty() ? 0 : Numero(dados.linhas[0][0]);
}

void ClassInutilizacao::Abandonar(ClassDatabase& database, const Numeracao& numeracao, long numero, const wxString& motivo)
{
    if (!Resolvido(database, numeracao, numero)) {
        Inserir(database, numeracao, wxString(), numero, numero, SEM_USO, motivo, 0, wxString());
    }
}

void ClassInutilizacao::JaUsado(ClassDatabase& database, const Numeracao& numeracao, long numero, int cstat, const wxString& motivo)
{
    if (!Resolvido(database, numeracao, numero)) {
        Inserir(database, numeracao, wxString(), numero, numero, USADO_FORA, L"A Sefaz já tinha este número quando a nota foi enviada", cstat, motivo);
    }
}
