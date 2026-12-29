#include "ClassNFe.h"
#include "ClassNotaFiscal.h"
#include "Util.h"
#include "Vigencia.h"
#include <algorithm>
#include <random>

using Json = ClassNFe::Json;
using Grupo = ClassXmlNFe::Grupo;

static const wchar_t* const NOME_HOMOLOGACAO = L"NF-E EMITIDA EM AMBIENTE DE HOMOLOGACAO - SEM VALOR FISCAL";
static const wchar_t* const PRODUTO_HOMOLOGACAO = L"NOTA FISCAL EMITIDA EM AMBIENTE DE HOMOLOGACAO - SEM VALOR FISCAL";
static const char* const NOME_PROGRAMA = "MILIOGO:ERP";

static wxString Texto(const Json& objeto, const char* campo)
{
    const auto valor = objeto.find(campo);
    return valor != objeto.end() ? TextoDoJson(*valor).Strip(wxString::both) : wxString();
}

static bool Marcado(const Json& objeto, const char* campo)
{
    const auto valor = objeto.find(campo);
    return valor != objeto.end() && *valor == true;
}

static bool Um(const wxString& texto, std::initializer_list<const char*> opcoes)
{
    return std::any_of(opcoes.begin(), opcoes.end(), [&](const char* opcao) { return texto == opcao; });
}

static wxString Digitos(const wxString& texto)
{
    wxString numeros;
    for (const wxUniChar letra : texto) {
        if (letra >= '0' && letra <= '9') {
            numeros += letra;
        }
    }
    return numeros;
}

// CNPJ ou CPF, conforme o tamanho. O caminho e o do grupo, com a barra.
static void PorDocumento(const Grupo& grupo, const std::string& caminho, const wxString& documento)
{
    grupo.Por(caminho + (documento.length() == 11 ? "CPF" : "CNPJ"), documento);
}

ClassNFe::ClassNFe(ClassDatabase& database, const Json& estrutura, const Json& nota, const Emissao& emissao)
    : database(database), estrutura(estrutura), nota(nota), emissao(emissao), raiz(xml.Raiz()), nfce(Texto(nota, "modelo") == "65")
{
    PorNomes(estrutura.at("campos"));
    for (const auto& nome : std::initializer_list<std::pair<const char*, const wchar_t*>>{ { "xNome", L"Nome" }, { "xFant", L"Fantasia" },
            { "CNPJ", L"CNPJ" }, { "CPF", L"CPF" }, { "IE", L"Inscrição estadual" }, { "IM", L"Inscrição municipal" }, { "CNAE", L"CNAE" },
            { "CRT", L"Regime tributário" }, { "enderEmit/xLgr", L"Rua" }, { "enderEmit/nro", L"Número" }, { "enderEmit/xCpl", L"Complemento" },
            { "enderEmit/xBairro", L"Bairro" }, { "enderEmit/CEP", L"CEP" }, { "enderEmit/fone", L"Telefone" } }) {
        nomes["emit/" + std::string(nome.first)] = L"Cadastro da empresa: " + wxString(nome.second);
    }
    for (const auto& nome : std::initializer_list<std::pair<const char*, const wchar_t*>>{ { "CNPJ", L"CNPJ" }, { "CPF", L"CPF" },
            { "xNome", L"Nome" }, { "IE", L"Inscrição estadual" }, { "UF", L"UF" } }) {
        nomes["transp/transporta/" + std::string(nome.first)] = L"Cadastro da transportadora: " + wxString(nome.second);
    }
    xml.SetNomes(nomes);
}

// Como a pessoa ve cada campo, para as mensagens: "Destinatário: Bairro".
void ClassNFe::PorNomes(const Json& campos)
{
    for (const auto& campo : campos.items()) {
        const Json& no = campo.value();
        const wxString caption = Texto(no, "caption");
        const auto por = [&](const Json& do_xml, const wxString& nome) {
            for (const Json& caminho : do_xml.is_array() ? do_xml : Json::array({ do_xml })) {
                nomes.insert({ caminho.get<std::string>(), nome });
            }
        };
        if (no.contains("nfe")) {
            por(no.at("nfe"), caption);
        }
        if (!no.contains("campos")) {
            continue;
        }
        for (const auto& filho : no.at("campos").items()) {
            if (filho.value().contains("nfe")) {
                por(filho.value().at("nfe"), caption + ": " + Texto(filho.value(), "caption"));
            }
        }
        PorNomes(no.at("campos"));
    }
}

// ---- Do layout para o XML

void ClassNFe::PorCampos(const Json& campos, const Json& valores, const Grupo& grupo, const std::string& prefixo, const Caminho& caminho)
{
    for (const auto& campo : campos.items()) {
        const Json& no = campo.value();
        const auto valor = valores.find(campo.key());
        const std::string tipo = no.value("tipo", "");
        if (valor == valores.end() || tipo == "lista") {
            continue;
        }
        const bool lookup = no.contains("banco") && no.at("banco").value("gravar", "") == "lookup";
        if (tipo == "objeto" && !lookup) {
            PorCampos(no.at("campos"), *valor, grupo, prefixo, caminho);
            continue;
        }
        if (!no.contains("nfe")) {
            continue;
        }
        std::vector<std::string> destinos;
        for (const Json& destino : no.at("nfe").is_array() ? no.at("nfe") : Json::array({ no.at("nfe") })) {
            const std::string inteiro = caminho ? caminho(destino.get<std::string>()) : destino.get<std::string>();
            if (!inteiro.empty() && inteiro.rfind(prefixo, 0) == 0) {
                destinos.push_back(inteiro.substr(prefixo.length()));
            }
        }
        if (destinos.empty()) {
            continue;
        }
        if (lookup) {
            PorLookup(Texto(no.at("banco"), "tabela"), destinos[0], *valor, grupo);
        }
        else if (tipo == "cpf-cnpj" && destinos.size() == 2) {
            PorDocumento(grupo, destinos[0].substr(0, destinos[0].rfind('/') + 1), TextoDoJson(*valor));
        }
        else {
            for (const std::string& destino : destinos) {
                grupo.Por(destino, *valor);
            }
        }
    }
}

void ClassNFe::PorLookup(const wxString& tabela, const std::string& destino, const Json& valor, const Grupo& grupo)
{
    const std::string pasta = destino.substr(0, destino.rfind('/') + 1);
    if (tabela == "municipio") {
        grupo.Por(pasta + "cMun", Texto(valor, "cod_ibge"));
        grupo.Por(pasta + "xMun", Texto(valor, "nome"));
        grupo.Por(pasta + "UF", Texto(valor, "uf"));
    }
    else if (tabela == "produto") {
        grupo.Por(destino, Texto(valor, "sku"));
    }
    else if (tabela == "cfop") {
        grupo.Por(destino, Texto(valor, "codigo"));
    }
    else if (tabela == "cclasstrib" || tabela == "cclasstrib_is") { // o CST sao os tres primeiros numeros
        const wxString codigo = Texto(valor, "codigo");
        const std::string nome = destino.substr(pasta.length());
        grupo.Por(destino, codigo);
        grupo.Por(pasta + (nome == "cClassTribIS" ? "CSTIS" : nome == "cClassTribReg" ? "CSTReg" : "CST"), codigo.Left(3));
    }
}

// ---- Identificacao

wxDateTime ClassNFe::Agora(const wxString& uf, wxString& fuso)
{
    const int horas = uf == "AC" ? -5 : Um(uf, { "AM", "MT", "MS", "RO", "RR" }) ? -4 : -3; // sem horario de verao desde 2019
    fuso = wxString::Format("-%02d:00", -horas);
    return wxDateTime::Now().ToTimezone(wxDateTime::TimeZone::Make(horas * 3600));
}

wxString ClassNFe::NovoCodigo(long numero)
{
    std::random_device sorteio;
    std::uniform_int_distribution<long> entre(1, 99999999);
    while (true) {
        const wxString codigo = wxString::Format("%08ld", entre(sorteio));
        bool iguais = true, sequencia = true; // 11111111 e 12345678: a Sefaz recusa os previsiveis (rejeicao 897)
        for (size_t i = 1; i < codigo.length(); i++) {
            const int anterior = codigo[i - 1].GetValue(), atual = codigo[i].GetValue();
            iguais = iguais && atual == anterior;
            sequencia = sequencia && atual - '0' == (anterior - '0' + 1) % 10;
        }
        if (!iguais && !sequencia && codigo != wxString::Format("%08ld", numero)) {
            return codigo;
        }
    }
}

void ClassNFe::MontarIde(void)
{
    const DataSet dados = database.Execute("SELECT nome, tipo, entrada_saida, finalidade FROM natureza_operacao WHERE id = " +
        database.Escapar(Texto(nota.at("natureza"), "id")));
    if (dados.linhas.empty()) {
        throw ERPException(L"A natureza da operação da nota não foi encontrada.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    natureza = linha[1];

    // O destino sai do CFOP: 1 e 5 no estado, 2 e 6 em outro, 3 e 7 no exterior.
    wxString destino;
    int numero = 0;
    for (const Json& item : nota.at("itens")) {
        const wxString cfop = Texto(item.at("cfop"), "codigo");
        numero++;
        if (cfop.empty()) {
            throw ERPException(wxString::Format(L"Falta o CFOP no item %d (%s).", numero, Texto(item, "descricao")));
        }
        const wxString dele = Um(cfop.Left(1), { "1", "5" }) ? "1" : Um(cfop.Left(1), { "2", "6" }) ? "2" : "3";
        if (Um(cfop.Left(1), { "1", "2", "3" }) != (linha[2] == "E")) {
            throw ERPException(wxString::Format(L"O CFOP %s, do item %d, é de %s, e a natureza da operação é de %s.", cfop, numero,
                linha[2] == "E" ? L"saída" : L"entrada", linha[2] == "E" ? L"entrada" : L"saída"));
        }
        if (!destino.empty() && destino != dele) {
            throw ERPException(L"A nota tem CFOP de dentro e de fora do estado. Todos os itens precisam ser do mesmo tipo.");
        }
        destino = dele;
    }
    if (destino.empty()) {
        throw ERPException(L"A nota está sem itens.");
    }

    const wxString data = Texto(nota, "data_emissao").Left(10), hoje = wxDateTime::Now().FormatISODate();
    if (data > hoje) { // em ISO, a ordem do texto e a das datas
        throw ERPException(L"A data de emissão da nota ainda não chegou. A Sefaz só aceita até hoje.");
    }
    wxString fuso;
    const wxDateTime agora = Agora(uf, fuso);
    wxString contingencia = emissao.contingencia.Left(19);
    contingencia.Replace(" ", "T");
    emitida = (!contingencia.empty() ? contingencia : nfce || data == hoje ? agora.FormatISOCombined() : data + "T12:00:00") + fuso;
    const wxString saida = Texto(nota, "data_saida").Left(10);

    const Grupo ide = raiz.Novo("ide");
    ide.Por("cUF", Json(emissao.codigo_uf));
    ide.Por("cNF", emissao.codigo);
    ide.Por("natOp", linha[0]);
    ide.Por("mod", Texto(nota, "modelo"));
    ide.Por("serie", Json(emissao.serie));
    ide.Por("nNF", Json(emissao.numero));
    ide.Por("dhEmi", emitida);
    ide.Por("dhSaiEnt", nfce || saida.empty() ? wxString() : saida == data ? emitida : saida + "T08:00:00" + fuso);
    ide.Por("tpNF", wxString(linha[2] == "E" ? "0" : "1"));
    ide.Por("idDest", destino);
    ide.Por("tpImp", Json(nfce ? 4 : 1)); // DANFE da NFC-e, ou em retrato
    ide.Por("tpEmis", Json(contingencia.empty() ? 1 : 9)); // normal, ou em contingencia offline
    if (!contingencia.empty()) {
        ide.Por("dhCont", emitida);
        ide.Por("xJust", emissao.motivo);
    }
    ide.Por("tpAmb", Json(emissao.ambiente));
    ide.Por("finNFe", linha[3]);
    ide.Por("indFinal", Json(Marcado(nota, "consumidor_final")));
    ide.Por("indPres", Texto(nota, "presenca"));
    ide.Por("procEmi", Json(0)); // programa do contribuinte
    ide.Por("verProc", wxString(NOME_PROGRAMA));
    for (const Json& referencia : nota.at("referencias")) {
        ide.Novo("NFref").Por("refNFe", Texto(referencia, "chave"));
    }
}

void ClassNFe::MontarEmitente(void)
{
    const wxString id = database.Escapar(Texto(nota.at("empresa"), "id"));
    const DataSet dados = database.Execute("SELECT p.nome, p.fantasia, p.cpf_cnpj, p.ie, e.rua, e.numero, e.complemento, e.bairro, e.cep, "
        "m.cod_ibge, m.nome, m.uf, t.numero, s.inscricao_municipal, c.codigo, s.crt, s.regime_ibs_cbs "
        "FROM pessoa p JOIN empresa s ON s.id_pessoa = p.id "
        "LEFT JOIN pessoa_endereco e ON e.id = (SELECT id FROM pessoa_endereco WHERE id_pessoa = p.id AND u_delete IS NULL ORDER BY padrao DESC, id LIMIT 1) "
        "LEFT JOIN pessoa_telefone t ON t.id = (SELECT id FROM pessoa_telefone WHERE id_pessoa = p.id AND u_delete IS NULL ORDER BY padrao DESC, id LIMIT 1) "
        "LEFT JOIN municipio m ON m.id = e.id_municipio LEFT JOIN cnae c ON c.id = s.id_cnae WHERE p.id = " + id);
    if (dados.linhas.empty()) {
        throw ERPException(L"A empresa da nota não foi encontrada.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    uf = linha[11];
    if (linha[2].empty() || linha[3].empty()) {
        throw ERPException(linha[2].empty() ? L"O cadastro da empresa está sem o CNPJ." : L"O cadastro da empresa está sem a inscrição estadual.");
    }
    MontarIde();
    raiz.Por("ide/cMunFG", linha[9]);

    const Grupo emit = raiz.Novo("emit");
    PorDocumento(emit, "", linha[2]);
    emit.Por("xNome", linha[0].Left(60));
    emit.Por("xFant", linha[1].Left(60));
    emit.Por("enderEmit/xLgr", linha[4].Left(60));
    emit.Por("enderEmit/nro", linha[5].empty() ? wxString("S/N") : linha[5]);
    emit.Por("enderEmit/xCpl", linha[6].Left(60));
    emit.Por("enderEmit/xBairro", linha[7].Left(60));
    emit.Por("enderEmit/cMun", linha[9]);
    emit.Por("enderEmit/xMun", linha[10].Left(60));
    emit.Por("enderEmit/UF", uf);
    emit.Por("enderEmit/CEP", linha[8]);
    emit.Por("enderEmit/cPais", Json(1058));
    emit.Por("enderEmit/xPais", wxString("BRASIL"));
    const wxString telefone = Digitos(linha[12]);
    emit.Por("enderEmit/fone", telefone.length() >= 6 && telefone.length() <= 14 ? telefone : wxString());
    emit.Por("IE", linha[3]);
    if (!linha[13].empty()) { // no schema, o CNAE so entra com a inscricao municipal
        emit.Por("IM", linha[13]);
        emit.Por("CNAE", linha[14]);
    }
    emit.Por("CRT", linha[15]);
    emit.Por("tpRegimeIBSCBS", linha[16]);

    const wxString documento = linha[2].length() == 11 ? "000" + linha[2] : linha[2];
    chave = wxString::Format("%02d", emissao.codigo_uf) + emitida.Mid(2, 2) + emitida.Mid(5, 2) + documento + Texto(nota, "modelo") +
        wxString::Format("%03d%09ld%d", emissao.serie, emissao.numero, emissao.contingencia.empty() ? 1 : 9) + emissao.codigo;
    chave += ClassNotaFiscal::DigitoDaChave(chave);
    raiz.Por("@versao", wxString("4.00"));
    raiz.Por("@Id", "NFe" + chave);
    raiz.Por("ide/cDV", chave.Right(1));
}

void ClassNFe::CompletarEndereco(void)
{
    if (Texto(nota.at("destinatario"), "numero").empty()) {
        raiz.Por("dest/enderDest/nro", wxString("S/N"));
    }
    raiz.Por("dest/enderDest/cPais", Json(1058));
    raiz.Por("dest/enderDest/xPais", wxString("BRASIL"));
}

void ClassNFe::MontarDestinatario(void)
{
    const Json& destinatario = nota.at("destinatario");
    if (nfce) { // quem compra pode nao se identificar, e o endereco so interessa na entrega em casa
        if (Texto(destinatario, "cpf_cnpj").empty()) {
            return;
        }
        const bool entrega = Texto(nota, "presenca") == "4";
        PorCampos(estrutura.at("campos").at("destinatario").at("campos"), destinatario, raiz, "", [&](const std::string& caminho) {
            return caminho == "dest/IE" || caminho == "dest/indIEDest" || (caminho.rfind("dest/enderDest/", 0) == 0 && !entrega) ? std::string() : caminho;
        });
        raiz.Por("dest/indIEDest", Json(9));
        if (entrega) {
            CompletarEndereco();
        }
        if (emissao.ambiente == 2 && raiz.Tem("dest/xNome")) {
            raiz.Por("dest/xNome", wxString(NOME_HOMOLOGACAO));
        }
        return;
    }
    if (Texto(destinatario, "cpf_cnpj").empty()) {
        throw ERPException(L"Preencha o CPF ou o CNPJ do cliente, na aba dos dados dele. A NF-e não pode sair sem ele.");
    }
    if (Texto(destinatario, "indicador_ie").empty()) {
        throw ERPException(L"Diga se o cliente é contribuinte do ICMS, na aba dos dados dele.");
    }
    const Json& campos = estrutura.at("campos");
    PorCampos(campos.at("destinatario").at("campos"), destinatario, raiz, "", [&](const std::string& caminho) {
        // So o contribuinte tem a inscricao na nota: a Sefaz recusa a dos outros.
        return caminho == "dest/IE" && Texto(destinatario, "indicador_ie") != "1" ? std::string() : caminho;
    });
    if (Texto(destinatario, "indicador_ie") == "1" && Texto(destinatario, "ie").empty()) {
        throw ERPException(L"O cliente está como contribuinte do ICMS, e falta a inscrição estadual dele.");
    }
    CompletarEndereco();
    if (emissao.ambiente == 2) {
        raiz.Por("dest/xNome", wxString(NOME_HOMOLOGACAO));
    }
    const DataSet dados = database.Execute("SELECT suframa FROM pessoa WHERE id = " + database.Escapar("0" + Texto(nota.at("cliente"), "id")));
    if (!dados.linhas.empty()) {
        raiz.Por("dest/ISUF", dados.linhas[0][0]);
    }
    for (const char* local : { "retirada", "entrega" }) {
        if (Marcado(nota.at(local), "outro")) {
            PorCampos(campos.at(local).at("campos"), nota.at(local), raiz, "");
            if (Texto(nota.at(local), "numero").empty()) {
                raiz.Por(std::string(local) + "/nro", wxString("S/N"));
            }
        }
    }
}

// ---- Itens

void ClassNFe::MontarItem(const Json& item, int numero)
{
    const wxString onde = wxString::Format(L"item %d (%s)", numero, Texto(item, "descricao"));
    const Json& icms = item.at("icms");
    std::map<std::string, std::string> grupos; // o que o CST de cada imposto abre
    grupos["ICMS"] = Texto(icms, "csosn").empty() ? ClassXmlNFe::Situacao("ICMS", "CST", Texto(icms, "cst")) :
        ClassXmlNFe::Situacao("ICMS", "CSOSN", Texto(icms, "csosn"));
    grupos["IPI"] = ClassXmlNFe::Situacao("IPI", "CST", Texto(item.at("ipi"), "cst"));
    grupos["PIS"] = ClassXmlNFe::Situacao("PIS", "CST", Texto(item.at("pis"), "cst"));
    grupos["COFINS"] = ClassXmlNFe::Situacao("COFINS", "CST", Texto(item.at("cofins"), "cst"));
    if (grupos["ICMS"].empty()) {
        throw ERPException(wxString::Format(L"Falta o CST ou o CSOSN do ICMS no %s. Acerte a regra na família tributária do produto, ou escolha no item.", onde));
    }

    const Grupo det = raiz.Novo("det");
    det.Por("@nItem", Json(numero));
    PorCampos(estrutura.at("campos").at("itens").at("campos"), item, det, "det/", [&](const std::string& original) {
        std::string caminho = original;
        const size_t asterisco = caminho.find("/*/");
        if (asterisco != std::string::npos) {
            const std::string& grupo = grupos[caminho.substr(std::string("det/imposto/").length(), asterisco - std::string("det/imposto/").length())];
            caminho = grupo.empty() ? std::string() : caminho.substr(0, asterisco + 1) + grupo + caminho.substr(asterisco + 2);
        }
        const auto dentro = [&](const char* pasta) { return caminho.rfind(pasta, 0) == 0; };
        if ((dentro("det/imposto/IPI/") && grupos["IPI"].empty()) || (dentro("det/imposto/IPI/IPITrib/") && grupos["IPI"] != "IPITrib") ||
            (dentro("det/imposto/ICMSUFDest/") && !Marcado(icms, "difal"))) {
            return std::string();
        }
        return ClassXmlNFe::Existe(caminho) ? caminho : std::string(); // o campo pode nao ser deste grupo
    });

    if (nfce && numero == 1 && emissao.ambiente == 2) {
        det.Por("prod/xProd", wxString(PRODUTO_HOMOLOGACAO));
    }
    for (const char* campo : { "prod/cEAN", "prod/cEANTrib" }) {
        if (!det.Tem(campo)) {
            det.Por(campo, wxString("SEM GTIN"));
        }
    }
    const DataSet dados = database.Execute("SELECT p.fci, f.ex_tipi FROM produto p LEFT JOIN familia_tributaria f ON f.id = p.id_familia_tributaria "
        "WHERE p.id = " + database.Escapar(Texto(item.at("produto"), "id")));
    if (!dados.linhas.empty()) {
        if (Um(Texto(icms, "origem"), { "3", "5", "8" })) { // com conteudo importado
            det.Por("prod/nFCI", dados.linhas[0][0].Upper());
        }
        det.Por("prod/EXTIPI", dados.linhas[0][1]);
    }
    CompletarImpostos(det, grupos);
    MontarLotes(item, det);
}

// O que o schema pede e o calculo deixa vazio, e as somas que so existem no XML.
void ClassNFe::CompletarImpostos(const Grupo& det, const std::map<std::string, std::string>& grupos) const
{
    const auto zerar = [&](const std::string& pasta, const std::string& base, const std::string& quantidade, const std::string& aliquota,
        const std::string& valor) {
        if (!det.Tem(pasta + base) && !det.Tem(pasta + quantidade)) {
            det.Por(pasta + base, Json(0));
            det.Por(pasta + aliquota, Json(0));
        }
        if (!det.Tem(pasta + valor)) {
            det.Por(pasta + valor, Json(0));
        }
    };
    if (grupos.at("IPI") == "IPITrib") {
        zerar("imposto/IPI/IPITrib/", "vBC", "qUnid", "pIPI", "vIPI");
    }
    if (grupos.at("PIS") == "PISOutr") {
        zerar("imposto/PIS/PISOutr/", "vBC", "qBCProd", "pPIS", "vPIS");
    }
    if (grupos.at("COFINS") == "COFINSOutr") {
        zerar("imposto/COFINS/COFINSOutr/", "vBC", "qBCProd", "pCOFINS", "vCOFINS");
    }
    if (det.Tem("imposto/IBSCBS/gIBSCBS")) {
        det.Por("imposto/IBSCBS/gIBSCBS/vIBS", det.Ler("imposto/IBSCBS/gIBSCBS/gIBSUF/vIBSUF") + det.Ler("imposto/IBSCBS/gIBSCBS/gIBSMun/vIBSMun"));
    }
}

// O grupo de rastreabilidade pede a fabricacao e a validade. O lote sem elas vai na informacao do item.
void ClassNFe::MontarLotes(const Json& item, const Grupo& det)
{
    wxString sem_datas;
    for (const Json& lote : item.at("lotes")) {
        const DataSet dados = database.Execute("SELECT lote, fabricacao, validade FROM produto_lote WHERE id = " +
            database.Escapar(Texto(lote.at("lote"), "id")));
        if (dados.linhas.empty()) {
            continue;
        }
        const std::vector<wxString>& linha = dados.linhas[0];
        if (linha[0].empty() || linha[1].empty() || linha[2].empty()) {
            sem_datas += (sem_datas.empty() ? "" : ", ") + (linha[0].empty() ? DataNaTela(linha[2].utf8_string()) : linha[0]);
            continue;
        }
        const Grupo rastro = det.Novo("prod/rastro");
        rastro.Por("nLote", linha[0]);
        rastro.Por("qLote", lote.at("quantidade"));
        rastro.Por("dFab", linha[1].Left(10));
        rastro.Por("dVal", linha[2].Left(10));
    }
    if (!sem_datas.empty()) {
        const wxString texto = Texto(item, "info_adicional");
        det.Por("infAdProd", ((texto.empty() ? wxString() : texto + " ") + "Lote: " + sem_datas).Left(500));
    }
}

// ---- Totais

void ClassNFe::MontarTotais(void)
{
    const Json& totais = nota.at("totais");
    const Grupo icms = raiz.Novo("total/ICMSTot");
    const auto somar = [&](const Grupo& grupo, const char* campo, const std::string& caminho) { grupo.Por(campo, xml.Somar("det/" + caminho)); };
    for (const char* campo : { "vBC", "vICMS", "vICMSDeson", "vFCP", "vBCST", "vFCPST", "vFCPSTRet", "qBCMono", "vICMSMono", "qBCMonoReten",
            "vICMSMonoReten", "qBCMonoRet", "vICMSMonoRet" }) {
        somar(icms, campo, std::string("imposto/ICMS/*/") + campo);
    }
    somar(icms, "vST", "imposto/ICMS/*/vICMSST");
    for (const char* campo : { "vFCPUFDest", "vICMSUFDest", "vICMSUFRemet" }) {
        somar(icms, campo, std::string("imposto/ICMSUFDest/") + campo);
    }
    for (const char* campo : { "vFrete", "vSeg", "vDesc", "vOutro" }) {
        somar(icms, campo, std::string("prod/") + campo);
    }
    somar(icms, "vIPI", "imposto/IPI/IPITrib/vIPI");
    somar(icms, "vIPIDevol", "impostoDevol/IPI/vIPIDevol");
    somar(icms, "vPIS", "imposto/PIS/*/vPIS");
    somar(icms, "vCOFINS", "imposto/COFINS/*/vCOFINS");
    icms.Por("vProd", totais.at("v_produtos")); // so os itens que somam na nota
    icms.Por("vNF", totais.at("v_nota"));

    if (xml.Tem("det/imposto/IS")) {
        raiz.Por("total/ISTot/vIS", xml.Somar("det/imposto/IS/vIS"));
    }
    if (xml.Tem("det/imposto/IBSCBS")) { // os campos que faltam a ClassXmlNFe completa com zero
        const Grupo reforma = raiz.Novo("total/IBSCBSTot");
        const std::string pasta = "imposto/IBSCBS/gIBSCBS/";
        somar(reforma, "vBCIBSCBS", pasta + "vBC");
        if (xml.Tem("det/" + pasta + "vBC")) {
            for (const std::string parte : { "UF", "Mun" }) {
                const std::string grupo = "gIBS" + parte;
                somar(reforma, ("gIBS/" + grupo + "/vDif").c_str(), pasta + grupo + "/gDif/vDif");
                somar(reforma, ("gIBS/" + grupo + "/vIBS" + parte).c_str(), pasta + grupo + "/vIBS" + parte);
            }
            somar(reforma, "gIBS/vIBS", pasta + "vIBS");
            somar(reforma, "gCBS/vDif", pasta + "gCBS/gDif/vDif");
            somar(reforma, "gCBS/vCBS", pasta + "gCBS/vCBS");
        }
        if (xml.Tem("det/imposto/IBSCBS/gTribSN")) {
            somar(reforma, "gTribSN/vIBSSN", "imposto/IBSCBS/gTribSN/gIBSSN/vIBSSN");
            somar(reforma, "gTribSN/vCBSSN", "imposto/IBSCBS/gTribSN/gCBSSN/vCBSSN");
        }
    }
    if (Decimal::DoJson(totais.at("v_total")) != Decimal::DoJson(totais.at("v_nota"))) { // com o IBS e a CBS cobrados
        raiz.Por("total/vNFTot", totais.at("v_total"));
    }
}

// ---- Transporte, pagamento e observacoes

void ClassNFe::MontarTransporte(void)
{
    const Json& transporte = nota.at("transporte");
    const bool com_frete = Texto(transporte, "mod_frete") != "9";
    PorCampos(estrutura.at("campos").at("transporte").at("campos"), transporte, raiz, "", [&](const std::string& caminho) {
        return (com_frete && !nfce) || caminho == "transp/modFrete" ? caminho : std::string();
    });
    const wxString id = Texto(transporte.at("transportadora"), "id");
    if (com_frete && !id.empty()) {
        const DataSet dados = database.Execute("SELECT p.nome, p.cpf_cnpj, p.ie, p.indicador_ie, e.rua, e.numero, e.complemento, e.bairro, m.nome, m.uf "
            "FROM pessoa p LEFT JOIN pessoa_endereco e ON e.id = (SELECT id FROM pessoa_endereco WHERE id_pessoa = p.id AND u_delete IS NULL "
            "ORDER BY padrao DESC, id LIMIT 1) LEFT JOIN municipio m ON m.id = e.id_municipio WHERE p.id = " + database.Escapar(id));
        if (!dados.linhas.empty()) {
            const std::vector<wxString>& linha = dados.linhas[0];
            const Grupo transportadora = raiz.Novo("transp/transporta");
            PorDocumento(transportadora, "", linha[1]);
            transportadora.Por("xNome", linha[0].Left(60));
            transportadora.Por("IE", linha[3] == "2" ? wxString("ISENTO") : linha[2]);
            wxString endereco = linha[4];
            for (size_t i = 5; i <= 7; i++) {
                endereco += (endereco.empty() || linha[i].empty() ? "" : ", ") + linha[i];
            }
            transportadora.Por("xEnder", endereco.Left(60).Strip(wxString::both));
            transportadora.Por("xMun", linha[8].Left(60));
            transportadora.Por("UF", linha[9]);
        }
    }
    if (nfce) {
        return;
    }
    const Json& campos = estrutura.at("campos").at("transporte").at("campos").at("volumes").at("campos");
    for (const Json& volume : transporte.at("volumes")) {
        PorCampos(campos, volume, raiz.Novo("transp/vol"), "transp/vol/");
    }
}

void ClassNFe::MontarPagamento(void)
{
    const Json& pagamentos = nota.at("pagamentos");
    struct Parcela { wxString vencimento; Decimal valor; };
    std::vector<Parcela> parcelas;
    if (pagamentos.empty()) {
        if (natureza == "V") {
            throw ERPException(L"Preencha a forma de pagamento, na aba Pagamento. Se a venda não tem pagamento, escolha \"Sem pagamento\".");
        }
        const Grupo sem = raiz.Novo("pag/detPag");
        sem.Por("tPag", wxString("90"));
        sem.Por("vPag", Json(0));
    }
    for (const Json& pagamento : pagamentos) {
        const Grupo grupo = raiz.Novo("pag/detPag");
        PorCampos(estrutura.at("campos").at("pagamentos").at("campos"), pagamento, grupo, "pag/detPag/");
        if (nfce && Um(Texto(pagamento, "forma"), { "03", "04", "17" }) && !grupo.Tem("card")) {
            grupo.Por("card/tpIntegra", Json(2)); // na NFC-e, o grupo do cartao e exigido. O ERP nao fala com a maquina dele
        }
        const wxString vencimento = Texto(pagamento, "vencimento").Left(10);
        if (Texto(pagamento, "prazo") == "1" && !vencimento.empty()) {
            if (vencimento < emitida.Left(10)) {
                throw ERPException(wxString::Format(L"O vencimento de %s, na aba Pagamento, é antes da emissão da nota.",
                    DataNaTela(vencimento.utf8_string())));
            }
            parcelas.push_back({ vencimento, Decimal::DoJson(pagamento.at("valor")) });
        }
    }
    raiz.Por("pag/vTroco", nota.at("totais").at("troco"));
    if (parcelas.empty() || nfce) { // ela nao aceita a cobranca
        return;
    }
    // A data de cada parcela vai na cobranca, e nao no pagamento (dPag), que so aceita data que ja passou.
    std::stable_sort(parcelas.begin(), parcelas.end(), [](const Parcela& a, const Parcela& b) { return a.vencimento < b.vencimento; });
    Decimal total;
    int numero = 0;
    const Grupo cobranca = raiz.Novo("cobr");
    for (const Parcela& parcela : parcelas) {
        const Grupo duplicata = cobranca.Novo("dup");
        duplicata.Por("nDup", wxString::Format("%03d", ++numero));
        duplicata.Por("dVenc", parcela.vencimento);
        duplicata.Por("vDup", parcela.valor);
        total += parcela.valor;
    }
    cobranca.Por("fat/nFat", wxString::Format("%ld", emissao.numero));
    cobranca.Por("fat/vOrig", total);
    cobranca.Por("fat/vLiq", total);
}

void ClassNFe::MontarObservacoes(void)
{
    const Json& observacoes = nota.at("observacoes");
    // So a venda sem a presenca do cliente diz se teve um intermediador, como um marketplace.
    const bool a_distancia = Um(Texto(nota, "presenca"), { "2", "3", "4", "9" });
    PorCampos(estrutura.at("campos").at("observacoes").at("campos"), observacoes, raiz, "", [&](const std::string& caminho) {
        const bool intermediador = caminho.rfind("infIntermed/", 0) == 0;
        return (caminho == "ide/indIntermed" && !a_distancia) || (intermediador && (!a_distancia || Texto(observacoes, "intermediador") != "1")) ?
            std::string() : caminho;
    });
    if (a_distancia && !xml.Tem("ide/indIntermed")) {
        raiz.Por("ide/indIntermed", Json(0));
    }
    // As mensagens das regras dos impostos, como a do artigo da lei, vao uma vez cada.
    std::vector<wxString> textos;
    for (const Json& item : nota.at("itens")) {
        const wxString mensagem = Texto(item, "mensagem");
        if (!mensagem.empty() && std::find(textos.begin(), textos.end(), mensagem) == textos.end()) {
            textos.push_back(mensagem);
        }
    }
    textos.push_back(Texto(observacoes, "complementar"));
    wxString texto;
    for (const wxString& parte : textos) {
        texto += (texto.empty() || parte.empty() ? "" : "; ") + parte;
    }
    raiz.Por("infAdic/infCpl", texto);
}

std::string ClassNFe::Montar(void)
{
    MontarEmitente(); // comeca por ele, que tem o estado
    MontarDestinatario();
    int numero = 0;
    for (const Json& item : nota.at("itens")) {
        MontarItem(item, ++numero);
    }
    MontarTotais();
    if (!nfce) {
        MontarInscricaoST();
    }
    MontarTransporte();
    MontarPagamento();
    MontarObservacoes();
    return xml.InfNFe();
}

// A empresa que recolhe a ST em outro estado tem uma inscricao la.
void ClassNFe::MontarInscricaoST(void)
{
    if (!(xml.Somar("det/imposto/ICMS/*/vICMSST") > 0)) {
        return;
    }
    const wxString destino = Texto(nota.at("destinatario").at("municipio"), "uf");
    const DataSet dados = database.Execute("SELECT ie FROM empresa_ie_st WHERE u_delete IS NULL AND id_empresa = " +
        database.Escapar(Texto(nota.at("empresa"), "id")) + " AND uf = " + database.Escapar(destino) + " LIMIT 1");
    if (destino != uf && !dados.linhas.empty()) {
        raiz.Por("emit/IEST", dados.linhas[0][0]);
    }
}
