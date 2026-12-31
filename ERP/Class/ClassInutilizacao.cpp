#include "ClassInutilizacao.h"
#include "ClassEmissorNFe.h"
#include "ClassNFe.h"
#include "ClassXmlNFe.h"
#include "Util.h"
#include <algorithm>
#include <iterator>
#include <tuple>

static const char* const NAMESPACE = "http://www.portalfiscal.inf.br/nfe";
static const int SERVICO_DESATIVADO = 998, JA_PEDIDA = 563;
static const size_t MAXIMO_PEDIDOS = 50; // de uma vez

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

bool ClassInutilizacao::Dispensa(ClassDatabase& database, const wxString& uf)
{
    return uf == "AC" || uf == "BA" || uf == "SP" || !database.Execute("SELECT 1 FROM nota_fiscal_inutilizacao WHERE u_delete IS NULL AND cstat = " +
        Texto(SERVICO_DESATIVADO) + " AND uf = " + database.Escapar(uf) + " LIMIT 1").linhas.empty();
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

wxString ClassInutilizacao::ConferirMotivo(const wxString& digitado)
{
    const wxString motivo = ClassXmlNFe::Limpar(digitado);
    if (motivo.length() < MINIMO || motivo.length() > MAXIMO) {
        throw ERPException(wxString::Format(L"O motivo precisa ter de %zu a %zu letras, e tem %zu.", MINIMO, MAXIMO, motivo.length()));
    }
    return motivo;
}

void ClassInutilizacao::Travar(const wxString& empresa) // como em ClassEmissorNFe::Numerar()
{
    database.Execute("UPDATE empresa SET numero_ult_nfe = COALESCE(numero_ult_nfe, 0) + 0 WHERE id_pessoa = " + database.Escapar(empresa));
}

void ClassInutilizacao::Registrar(const wxString& empresa, const std::vector<Faixa>& faixas, const wxString& situacao, const wxString& digitado)
{
    const wxString motivo = ConferirMotivo(digitado), uf = ClassSefaz::LerUF(database, empresa);
    if (situacao != USADO_FORA && situacao != CONTROLE_INTERNO) {
        throw ERPException(L"Escolha o que aconteceu com os números.");
    }
    if (situacao == CONTROLE_INTERNO && !Dispensa(database, uf)) {
        throw ERPException(wxString::Format(L"A Sefaz de %s precisa ser avisada dos números sem uso, e só o controle interno não basta.", uf));
    }
    Transacao transacao(database);
    Travar(empresa);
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
            throw ERPException(L"Este registro já foi excluído ou é de um pedido enviado à Sefaz, que não pode ser excluído. Pesquise de novo.");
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

// ---- Pedido a Sefaz

// Na forma canonica, para ser assinado como esta.
static std::string Montar(const ClassSefaz& sefaz, const ClassInutilizacao::Faixa& faixa, const wxString& cnpj, const wxString& ano, const wxString& motivo)
{
    const std::string uf = std::to_string(sefaz.CodigoUF()), serie = Texto(Numero(faixa.serie)).utf8_string();
    const std::string id = uf + (ano + cnpj + faixa.modelo + wxString::Format("%03ld%09ld%09ld", Numero(faixa.serie), faixa.primeiro, faixa.ultimo)).utf8_string();
    const std::string info = std::string("<infInut xmlns=\"") + NAMESPACE + "\" Id=\"ID" + id + "\"><tpAmb>" + std::to_string(sefaz.Ambiente()) +
        "</tpAmb><xServ>INUTILIZAR</xServ><cUF>" + uf + "</cUF><ano>" + ano.utf8_string() + "</ano><CNPJ>" + cnpj.utf8_string() + "</CNPJ><mod>" +
        faixa.modelo.utf8_string() + "</mod><serie>" + serie + "</serie><nNFIni>" + std::to_string(faixa.primeiro) + "</nNFIni><nNFFin>" +
        std::to_string(faixa.ultimo) + "</nNFFin><xJust>" + ClassXmlNFe::Escapar(motivo.utf8_string()) + "</xJust></infInut>";
    const std::string pedido = ClassEmissorNFe::Assinar("inutNFe", " versao=\"4.00\"", info, sefaz.Certificado());
    ClassXmlNFe::ConferirNoEsquema(pedido, "inutNFe_v4.00.xsd");
    return pedido;
}

ClassInutilizacao::Resultado ClassInutilizacao::Inutilizar(const wxString& empresa, const std::vector<Faixa>& faixas, const wxString& digitado,
    const ClassSefaz::Executor& executor)
{
    const wxString motivo = ConferirMotivo(digitado), uf = ClassSefaz::LerUF(database, empresa);
    if (Dispensa(database, uf)) {
        throw ERPException(wxString::Format(L"A Sefaz de %s não recebe mais esse pedido. Basta guardar o motivo aqui.", uf));
    }
    const DataSet da_empresa = database.Execute("SELECT cpf_cnpj FROM pessoa WHERE id = " + database.Escapar(empresa));
    const wxString cnpj = da_empresa.linhas.empty() ? wxString() : da_empresa.linhas[0][0];
    if (cnpj.length() != 14) {
        throw ERPException(L"Só uma empresa com CNPJ pode pedir a inutilização à Sefaz.");
    }
    std::vector<Faixa> pedidos;
    const Series series = Ler(empresa);
    for (const Faixa& faixa : faixas) { // tudo o que da para recusar, antes do primeiro envio
        Conferir(series, faixa);
        for (long primeiro = faixa.primeiro; primeiro <= faixa.ultimo; primeiro += MAIOR_PEDIDO) {
            pedidos.push_back(faixa);
            pedidos.back().primeiro = primeiro;
            pedidos.back().ultimo = std::min(faixa.ultimo, primeiro + MAIOR_PEDIDO - 1);
        }
    }
    if (pedidos.size() > MAXIMO_PEDIDOS) {
        throw ERPException(wxString::Format(L"São números demais: seriam %zu pedidos de até %ld, e o máximo é %zu por vez. Confira a faixa ou envie por partes.",
            pedidos.size(), MAIOR_PEDIDO, MAXIMO_PEDIDOS));
    }
    std::map<wxString, std::unique_ptr<ClassSefaz>> sefaz; // de cada modelo
    for (const Faixa& pedido : pedidos) {
        std::unique_ptr<ClassSefaz>& dele = sefaz[pedido.modelo];
        if (!dele) {
            dele = std::make_unique<ClassSefaz>(database, empresa, pedido.modelo, executor);
        }
    }

    Resultado resultado;
    size_t homologados = 0, feitos = 0;
    for (const Faixa& faixa : pedidos) {
        ClassSefaz& dele = *sefaz[faixa.modelo];
        wxString texto, fuso;
        Desfecho desfecho = Desfecho::NaoEnviado;
        try {
            const wxString ano = ClassNFe::Agora(uf, fuso).Format("%y"), ambiente = Texto(dele.Ambiente());
            Transacao transacao(database);
            Travar(empresa);
            Conferir(Ler(empresa), faixa);
            const std::string xml = Montar(dele, faixa, cnpj, ano, motivo);
            Inserir(database, { empresa, faixa.modelo, ambiente, faixa.serie }, uf, faixa.primeiro, faixa.ultimo, ENVIADO, motivo, 0, wxString());
            const wxString id = wxString::Format("%lld", database.UltimoId());
            database.Execute("UPDATE nota_fiscal_inutilizacao SET ano = 20" + ano + ", xml = X'" + ParaHexadecimal(xml) + "' WHERE id = " + id);
            transacao.Confirmar();
            desfecho = Enviar(dele, id, xml, false, texto);
        }
        catch (const ERPException& e) {
            if (!feitos) {
                throw;
            }
            texto = e.Mensagem(); // os de antes ja foram, e a pessoa precisa saber
        }
        feitos++;
        homologados += desfecho == Desfecho::Homologado;
        resultado.enviou = resultado.enviou || desfecho != Desfecho::NaoEnviado;
        resultado.mensagem += (resultado.mensagem.empty() ? wxString() : wxString("\n\n")) + (faixa.primeiro == faixa.ultimo ? "O " : "Os ") + faixa.Texto() + ": " + texto;
        if (desfecho == Desfecho::SemResposta || desfecho == Desfecho::NaoEnviado || Dispensa(database, uf)) { // ou o servico acabou
            break;
        }
    }
    if (feitos < pedidos.size()) {
        resultado.mensagem += L"\n\nAs outras faixas não foram enviadas.";
    }
    resultado.certo = homologados == pedidos.size();
    return resultado;
}

ClassInutilizacao::Resultado ClassInutilizacao::Reenviar(const std::vector<wxString>& ids, const ClassSefaz::Executor& executor)
{
    Resultado resultado;
    size_t homologados = 0, feitos = 0;
    for (const wxString& id : ids) {
        const DataSet dados = database.Execute("SELECT id_empresa, modelo, serie, numero_inicial, numero_final, HEX(xml) FROM nota_fiscal_inutilizacao "
            "WHERE u_delete IS NULL AND situacao = 'E' AND xml IS NOT NULL AND id = " + database.Escapar(id));
        if (dados.linhas.empty()) {
            continue; // ja teve resposta
        }
        const std::vector<wxString>& linha = dados.linhas[0];
        Faixa faixa;
        faixa.modelo = linha[1];
        faixa.serie = linha[2];
        faixa.primeiro = Numero(linha[3]);
        faixa.ultimo = Numero(linha[4]);
        ClassSefaz sefaz(database, linha[0], linha[1], executor);
        wxString texto;
        const Desfecho desfecho = Enviar(sefaz, id, DeHexadecimal(linha[5]), true, texto);
        feitos++;
        homologados += desfecho == Desfecho::Homologado;
        resultado.mensagem += (resultado.mensagem.empty() ? wxString() : wxString("\n\n")) + (faixa.primeiro == faixa.ultimo ? "O " : "Os ") + faixa.Texto() + ": " + texto;
        if (desfecho == Desfecho::SemResposta) {
            break;
        }
    }
    if (!feitos) {
        throw ERPException(L"Só um pedido que ficou sem resposta pode ser enviado de novo.");
    }
    resultado.certo = homologados == feitos;
    resultado.enviou = true;
    return resultado;
}

ClassInutilizacao::Desfecho ClassInutilizacao::Enviar(ClassSefaz& sefaz, const wxString& id, const std::string& pedido, bool de_novo, wxString& texto)
{
    const ClassSefaz::Resposta resposta = sefaz.Inutilizar(pedido);
    // Nao conectou, o servico nao existe, esta parado ou recebeu pedidos demais: com certeza, este nao foi processado.
    if (!resposta.enviou || resposta.http == 404 || resposta.cstat == 108 || resposta.cstat == 109 || resposta.cstat == 656) {
        if (de_novo) { // mas o primeiro pode ter sido
            texto = L"o pedido continua sem resposta. Tente de novo mais tarde.\n" + resposta.Texto();
            return Desfecho::SemResposta;
        }
        database.Execute("UPDATE nota_fiscal_inutilizacao SET u_delete = " + wxString::Format("%lld", database.Usuario()) + ", ts_delete = " +
            database.SqlAgora() + " WHERE id = " + database.Escapar(id));
        texto = L"o pedido não foi enviado.\n" + resposta.Texto();
        return Desfecho::NaoEnviado;
    }
    if (!resposta.erro.empty() || !resposta.cstat || resposta.cstat == 999) { // erro nao catalogado: pode ter registrado
        texto = L"ainda não dá para saber se a Sefaz registrou o pedido. Ele ficou como enviado, e o botão Enviar de novo repete o mesmo pedido, sem risco.\n" +
            resposta.Texto();
        return Desfecho::SemResposta;
    }
    if (resposta.cstat == 102 || resposta.cstat == JA_PEDIDA) {
        Homologar(id, pedido, resposta);
        const wxString protocolo = ClassSefaz::Tag(resposta.xml, "nProt");
        texto = (resposta.cstat == 102 ? wxString(L"inutilização homologada pela Sefaz.") : wxString(L"a Sefaz já tinha a inutilização desta faixa.")) +
            (protocolo.empty() ? wxString() : " Protocolo " + protocolo + ".");
        return Desfecho::Homologado;
    }
    database.Execute("UPDATE nota_fiscal_inutilizacao SET situacao = 'J', cstat = " + Texto(resposta.cstat) + ", motivo = " +
        database.Escapar(resposta.xmotivo.Left(255)) + ", " + ClassEmissorNFe::Edicao(database) + " WHERE situacao = 'E' AND id = " + database.Escapar(id));
    texto = L"a Sefaz recusou o pedido, e nenhum número foi inutilizado.\n" + resposta.Texto();
    switch (resposta.cstat) {
    case 241:
        texto += L"\nAlgum número da faixa está em uma nota na Sefaz. Digite faixas menores para achar qual é, e registre esse como já usado em outro programa.";
        break;
    case 256:
        texto += L"\nParte da faixa já estava inutilizada. Digite faixas menores, e registre essa parte como já inutilizada em outro programa.";
        break;
    case SERVICO_DESATIVADO:
        texto += L"\nO estado não recebe mais esse pedido. Registre de novo: agora basta guardar o motivo aqui.";
        break;
    }
    return Desfecho::Recusado;
}

void ClassInutilizacao::Homologar(const wxString& id, const std::string& pedido, const ClassSefaz::Resposta& resposta)
{
    const std::string retorno = ClassSefaz::Elemento(resposta.xml, "retInutNFe");
    const wxString protocolo = ClassSefaz::Tag(retorno, "nProt");
    if (resposta.cstat == 102) {
        bool e_dele = !protocolo.empty();
        for (const char* campo : { "mod", "serie", "nNFIni", "nNFFin" }) {
            const wxString la = ClassSefaz::Tag(retorno, campo);
            e_dele = e_dele && (la.empty() || Numero(la) == Numero(ClassSefaz::Tag(pedido, campo)));
        }
        if (!e_dele) {
            throw ERPException(L"A Sefaz respondeu que os números foram inutilizados, mas o protocolo não é deste pedido. Use Enviar de novo, para conferir.");
        }
    }
    wxString quando = ClassSefaz::Tag(retorno, "dhRecbto").Left(19);
    quando.Replace("T", " ");
    database.Execute("UPDATE nota_fiscal_inutilizacao SET situacao = 'H', cstat = " + Texto(resposta.cstat) + ", motivo = " +
        database.Escapar(resposta.xmotivo.Left(255)) + (protocolo.empty() ? wxString() : ", protocolo = " + database.Escapar(protocolo) +
        ", xml = X'" + ParaHexadecimal(std::string("<?xml version=\"1.0\" encoding=\"UTF-8\"?><ProcInutNFe xmlns=\"") + NAMESPACE + "\" versao=\"4.00\">" +
        pedido + retorno + "</ProcInutNFe>") + "'") + (quando.length() == 19 ? ", ts_registro = " + database.Escapar(quando) : wxString()) + ", " +
        ClassEmissorNFe::Edicao(database) + " WHERE situacao = 'E' AND id = " + database.Escapar(id));
}

ClassInutilizacao::Arquivo ClassInutilizacao::LerXML(ClassDatabase& database, const wxString& id)
{
    const DataSet dados = database.Execute("SELECT HEX(xml), protocolo FROM nota_fiscal_inutilizacao WHERE u_delete IS NULL AND situacao = 'H' AND "
        "xml IS NOT NULL AND id = " + database.Escapar(id));
    if (dados.linhas.empty()) {
        throw ERPException(L"Só uma faixa inutilizada na Sefaz tem o XML.");
    }
    const std::string xml = DeHexadecimal(dados.linhas[0][0]), id_xml = ClassSefaz::Elemento(xml, "infInut");
    const size_t inicio = id_xml.find(" Id=\"ID");
    const wxString nome = inicio == std::string::npos ? id : wxString::FromUTF8(id_xml.substr(inicio + 7, id_xml.find('"', inicio + 7) - inicio - 7));
    return { nome + (dados.linhas[0][1].empty() ? "-inutNFe.xml" : "-procInutNFe.xml"), xml }; // sem o protocolo, e so o pedido
}

// ---- Avisos

ClassInutilizacao::Alerta ClassInutilizacao::Avisar(ClassDatabase& database)
{
    ClassInutilizacao inutilizacao(database);
    Alerta alerta;
    size_t outras = 0;
    for (const std::vector<wxString>& empresa : database.Execute("SELECT e.id_pessoa, p.nome FROM empresa e JOIN pessoa p ON p.id = e.id_pessoa "
            "WHERE e.u_delete IS NULL ORDER BY p.nome, e.id_pessoa").linhas) {
        wxString uf;
        try {
            uf = ClassSefaz::LerUF(database, empresa[0]);
        }
        catch (const DatabaseException&) {
            throw;
        }
        catch (const ERPException&) { // sem o municipio, ela nem emite
            continue;
        }
        const wxString ambiente = inutilizacao.Ambiente(empresa[0]);
        const long pedidos = Numero(database.Execute("SELECT COUNT(*) FROM nota_fiscal_inutilizacao WHERE u_delete IS NULL AND situacao = 'E' AND "
            "id_empresa = " + empresa[0] + " AND ambiente = " + ambiente).linhas.at(0)[0]);
        long numeros = 0;
        wxDateTime primeiro; // o prazo que vence antes
        if (!Dispensa(database, uf)) {
            for (const Faixa& faixa : inutilizacao.Procurar(empresa[0])) {
                const wxDateTime prazo = Prazo(faixa.desde);
                if (prazo.IsValid() && prazo.GetYear() * 12 + prazo.GetMonth() <= wxDateTime::Today().GetYear() * 12 + wxDateTime::Today().GetMonth()) {
                    numeros += faixa.ultimo - faixa.primeiro + 1; // vence neste mes, ou ja venceu
                    primeiro = primeiro.IsValid() ? std::min(primeiro, prazo) : prazo;
                }
            }
        }
        if (!numeros && !pedidos) {
            continue;
        }
        if (!alerta.empresa.empty()) {
            outras++;
            continue;
        }
        alerta.empresa = empresa[0];
        alerta.texto = empresa[1] + ": ";
        if (numeros) {
            alerta.texto += wxString::Format(numeros == 1 ? L"%ld número sem uso para inutilizar na Sefaz. " : L"%ld números sem uso para inutilizar na Sefaz. ", numeros) +
                (primeiro < wxDateTime::Today() ? L"O prazo venceu em " : L"O prazo vai até ") + primeiro.Format("%d/%m/%Y") + ".";
        }
        if (pedidos) {
            alerta.texto += (numeros ? " " : "") + wxString::Format(pedidos == 1 ? L"%ld pedido de inutilização ficou sem resposta." :
                L"%ld pedidos de inutilização ficaram sem resposta.", pedidos);
        }
        if (ambiente == "2") {
            alerta.texto += L" É só um teste, em homologação.";
        }
    }
    if (outras) {
        alerta.texto += wxString::Format(outras == 1 ? L" Há mais %zu empresa com algo para resolver." : L" Há mais %zu empresas com algo para resolver.", outras);
    }
    return alerta;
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
