#include "ClassImpostoDevolvido.h"
#include "ClassException.h"
#include "ClassImposto.h"
#include "Util.h"
#include <algorithm>

using Json = ClassImpostoDevolvido::Json;
using LeitorNFe::Grupo;

static const std::set<std::string> DA_ST = { "modBCST", "pMVAST", "pRedBCST", "vBCST", "pICMSST", "vICMSST", "vBCFCPST", "pFCPST", "vFCPST",
    "vICMSSTDeson", "motDesICMSST" };

static wxString Texto(const Json& objeto, const std::string& campo)
{
    const auto valor = objeto.find(campo);
    return valor != objeto.end() ? TextoDoJson(*valor).Strip(wxString::both) : wxString();
}

static Decimal Numero(const Json& objeto, const std::string& campo)
{
    const auto valor = objeto.find(campo);
    return valor != objeto.end() ? Decimal::DoJson(*valor) : Decimal();
}

static Json OuVazio(const Decimal& valor)
{
    return valor.Sinal() == 0 ? Json() : valor.Json();
}

static bool Um(const wxString& texto, std::initializer_list<const char*> opcoes)
{
    return std::any_of(opcoes.begin(), opcoes.end(), [&](const char* opcao) { return texto == opcao; });
}

static void Esvaziar(Json& objeto, const std::set<std::string>& so = {}) // todos, se "so" estiver vazio
{
    for (auto& campo : objeto.items()) {
        if (!so.empty() && so.count(campo.key()) == 0) {
            continue;
        }
        Json& valor = campo.value();
        if (valor.is_object()) { // lookup
            Esvaziar(valor);
        }
        else {
            valor = valor.is_string() ? Json("") : valor.is_boolean() ? Json(false) : Json();
        }
    }
}

// Calcula ate aqui, e tira o que as outras ja levaram: o arredondamento fica na ultima.
Decimal ClassImpostoDevolvido::Proporcao(const std::string& grupo, const std::string& campo, const Decimal& inteiro, const Parte& parte, int casas) const
{
    const auto ate = [&](const Decimal& quantidade) {
        return quantidade < parte.quantidade ? (inteiro * quantidade / parte.quantidade).Arredondar(casas) : inteiro;
    };
    Decimal levado;
    const bool todas = !parte.outras.empty() && std::all_of(parte.outras.begin(), parte.outras.end(), [&](const Json& outra) {
        return !Texto(outra.at(grupo), campo).empty();
    });
    if (todas) {
        for (const Json& outra : parte.outras) {
            levado += Numero(outra.at(grupo), campo);
        }
    }
    else if (parte.antes.Sinal() > 0) { // sem a nota de todas, ou com o campo em outro lugar nelas
        levado = ate(parte.antes);
    }
    const Decimal valor = ate(parte.antes + parte.agora) - levado;
    return valor.Sinal() < 0 ? Decimal() : valor;
}

void ClassImpostoDevolvido::CopiarGrupo(const Grupo& det, const Parte& parte, const std::string& grupo, Json& item) const
{
    static const std::string RAIZ = "det/";
    const Json& campos = nota.Estrutura().at("campos").at("itens").at("campos").at(grupo).at("campos");
    for (const auto& campo : campos.items()) {
        const Json& no = campo.value();
        const auto nfe = no.find("nfe");
        if (nfe == no.end() || !nfe->is_string()) {
            continue;
        }
        std::string caminho = nfe->get<std::string>();
        const auto dentro = [&](const char* pasta) { return caminho.find(pasta) != std::string::npos; };
        // So valem para a operacao de quem vendeu: o Difal, o credito presumido e o Simples dele, e o que ele mesmo devolveu.
        if (caminho.rfind(RAIZ, 0) != 0 || dentro("/ICMSUFDest/") || dentro("/gCred/") || dentro("/gTribSN/") || dentro("/cAtivSN") || dentro("/impostoDevol/")) {
            continue;
        }
        caminho = caminho.substr(RAIZ.length());
        if (!det.Tem(caminho)) {
            continue;
        }
        const wxString texto = det.Texto(caminho);
        const std::string tipo = no.at("tipo").get<std::string>();
        Json& valor = item.at(grupo).at(campo.key());
        if (tipo == "objeto") {
            const Json& banco = no.at("banco");
            const DataSet dados = database.Execute("SELECT id FROM " + wxString::FromUTF8(banco.at("tabela").get<std::string>()) + " WHERE u_delete IS NULL AND codigo = " +
                database.Escapar(texto) + " ORDER BY id LIMIT 1");
            if (dados.linhas.empty()) {
                throw ERPException(wxString::Format(L"A nota de origem usa o código %s, em \"%s\", que não está cadastrado. Inclua em Cadastros > Fiscal.", texto,
                    TextoDoJson(no.at("caption"))));
            }
            valor = nota.LerLookup(no, dados.linhas[0][0]);
        }
        else if (tipo == "decimal") {
            const Decimal inteiro = det.Numero(caminho);
            const int casas = campo.key()[0] == 'q' ? 4 : no.value("precisao", 2);
            valor = (ClassImposto::EhValor(campo.key()) ? Proporcao(grupo, campo.key(), inteiro, parte, casas) : inteiro).Json();
        }
        else {
            valor = texto.utf8_string();
        }
    }
}

// O CST que diz o mesmo que o CSOSN do fornecedor, para a empresa que nao e do Simples.
static const char* DoSimples(const wxString& csosn)
{
    return csosn == "103" ? "40" : Um(csosn, { "300", "400" }) ? "41" : csosn == "500" ? "60" : "90";
}

void ClassImpostoDevolvido::AcertarICMS(const Grupo& det, const Parte& parte, Json& item, Resumo& resumo) const
{
    Json& icms = item.at("icms");
    const wxString cst = Texto(icms, "cst"), csosn = Texto(icms, "csosn");
    if (cst.empty() && csosn.empty()) {
        throw ERPException(wxString::Format(L"O item \"%s\" não tem o ICMS na nota de origem. Esta nota de devolução precisa ser digitada.", Texto(item, "descricao")));
    }
    resumo.com_st = parte.v_st.Sinal() > 0 || parte.v_fcp_st.Sinal() > 0 || Um(cst, { "10", "30", "60", "70" }) || Um(csosn, { "201", "202", "203", "500" });
    if (!empresa.mesmo_estado || empresa.simples) {
        icms["cBenef"] = icms["cBenefRBC"] = ""; // a tabela e de cada estado
    }

    // A desoneracao e o monofasico retido tem campo proprio, e saem do desconto e de outras despesas.
    const auto tirar = [&](const char* campo, const char* de) {
        const Decimal do_item = Numero(item, de), valor = Numero(icms, campo) < do_item ? Numero(icms, campo) : do_item;
        icms[campo] = OuVazio(valor);
        item[de] = OuVazio(do_item - valor);
    };
    if (!empresa.simples) {
        if (parte.deduz_desoneracao && !Texto(icms, "vICMSDeson").empty()) {
            tirar("vICMSDeson", "desconto");
            icms["indDeduzDeson"] = Texto(icms, "vICMSDeson").empty() ? "" : "1";
        }
        if (!Texto(icms, "vICMSMonoReten").empty()) {
            tirar("vICMSMonoReten", "outras");
        }
    }

    // O ICMS proprio, para que o fornecedor recupere. Do Simples, e o credito que ele tinha passado.
    const Json original = icms;
    Json proprio = { { "modBC", Texto(icms, "modBC").utf8_string() }, { "pRedBC", icms.at("pRedBC") }, { "vBC", icms.at("vBC") }, { "pICMS", icms.at("pICMS") },
        { "vICMS", icms.at("vICMS") } };
    if (!csosn.empty() && Numero(icms, "vICMS").Sinal() == 0 && Numero(icms, "vCredICMSSN").Sinal() > 0 && Numero(icms, "pCredSN").Sinal() > 0) {
        proprio = { { "modBC", "3" }, { "pRedBC", nullptr }, { "vBC", (Numero(icms, "vCredICMSSN") * 100 / Numero(icms, "pCredSN")).Arredondar(2).Json() },
            { "pICMS", icms.at("pCredSN") }, { "vICMS", icms.at("vCredICMSSN") } };
    }
    const bool tem_proprio = !Texto(proprio, "modBC").empty() && Numero(proprio, "vBC").Sinal() > 0 && Numero(proprio, "vICMS").Sinal() > 0 &&
        Numero(proprio, "pICMS").Sinal() > 0; // no XML, vao todos ou nenhum
    if (empresa.simples || !csosn.empty()) {
        const std::string origem = Texto(icms, "origem").utf8_string();
        const wxString novo = empresa.simples ? "900" : DoSimples(csosn);
        Esvaziar(icms);
        icms["origem"] = origem;
        icms[empresa.simples ? "csosn" : "cst"] = novo.utf8_string();
        if (novo == "60") { // o que foi retido antes, e so e informado
            for (const auto& campo : original.items()) {
                const std::string& nome = campo.key();
                if (nome == "pST" || nome == "vICMSSubstituto" || (nome.length() > 3 && nome.substr(nome.length() - 3) == "Ret" && nome.find("Mono") == std::string::npos)) {
                    icms[nome] = campo.value();
                }
            }
        }
        if (Um(novo, { "90", "900" })) {
            if (tem_proprio) {
                for (const auto& campo : proprio.items()) {
                    icms[campo.key()] = campo.value();
                }
            }
            for (const std::string& campo : DA_ST) {
                if (campo != "vICMSSTDeson" && campo != "motDesICMSST") {
                    icms[campo] = original.at(campo);
                }
            }
        }
    }

    const bool tem_campo = Numero(icms, "vICMSST").Sinal() > 0 || Numero(icms, "vFCPST").Sinal() > 0;
    if (empresa.st_no_campo && tem_campo) {
        icms["vICMSST"] = parte.v_st.Json();
        if (!Texto(icms, "vFCPST").empty()) {
            icms["vFCPST"] = parte.v_fcp_st.Json();
        }
        else if (parte.v_fcp_st.Sinal() > 0) {
            item["outras"] = (Numero(item, "outras") + parte.v_fcp_st).Json();
        }
        return;
    }
    resumo.v_st = parte.v_st;
    resumo.v_fcp_st = parte.v_fcp_st;
    resumo.base_st = parte.v_st.Sinal() > 0 ? Numero(original, "vBCST") : Decimal();
    resumo.base_fcp_st = parte.v_fcp_st.Sinal() > 0 ? Numero(original, "vBCFCPST") : Decimal();
    item["outras"] = OuVazio(Numero(item, "outras") + parte.v_st + parte.v_fcp_st);
    Esvaziar(icms, DA_ST);
    if (Um(Texto(icms, "cst"), { "10", "30", "70" })) { // eles exigem os campos da ST
        icms["cst"] = "90";
    }
}

void ClassImpostoDevolvido::AcertarIPI(const Parte& parte, Json& item, Resumo& resumo) const
{
    Json& ipi = item.at("ipi");
    const bool tinha = !Texto(ipi, "cst").empty();
    if (!empresa.ipi_devolvido && !empresa.simples && Numero(ipi, "vIPI").Sinal() > 0) {
        ipi["vIPI"] = parte.v_ipi.Json();
        ipi["calculo"] = Texto(ipi, "qUnid").empty() ? "P" : "Q";
        return;
    }
    if (empresa.ipi_devolvido || empresa.simples) {
        Esvaziar(ipi);
        if (empresa.simples && tinha) {
            ipi["cst"] = "99";
            ipi["cEnq"] = "999";
            ipi["calculo"] = "P";
        }
    }
    else if (tinha) {
        ipi["calculo"] = Texto(ipi, "qUnid").empty() ? "P" : "Q";
    }
    if (parte.v_ipi.Sinal() > 0) {
        Decimal percentual = parte.agora < parte.quantidade ? (parte.agora * 100 / parte.quantidade).Arredondar(2) : Decimal(100);
        if (percentual.Sinal() == 0) {
            Decimal::Ler("0.01", percentual);
        }
        ipi["pDevol"] = percentual.Json();
        ipi["vIPIDevol"] = parte.v_ipi.Json();
        resumo.v_ipi = parte.v_ipi;
    }
}

void ClassImpostoDevolvido::AcertarPisCofins(Json& item) const
{
    for (const char* grupo : { "pis", "cofins" }) {
        Json& imposto = item.at(grupo);
        if (empresa.simples) {
            Esvaziar(imposto);
            imposto["cst"] = "99";
        }
        if (!Texto(imposto, "cst").empty()) {
            imposto["calculo"] = Texto(imposto, "qBCProd").empty() ? "P" : "Q";
        }
    }
}

// O valor de cada um e o da devolucao, que e o que entra no total. O IBS fica dividido entre o estado e o municipio.
void ClassImpostoDevolvido::AcertarReforma(const Parte& parte, Json& item) const
{
    Json& reforma = item.at("reforma");
    if (!parte.cobrado) {
        return;
    }
    if (!Texto(reforma, "vIBSUF").empty()) {
        const Decimal do_estado = Numero(reforma, "vIBSUF"), do_municipio = parte.v_ibs - do_estado;
        const bool so_estado = Numero(reforma, "vIBSMun").Sinal() == 0 || do_municipio.Sinal() < 0;
        reforma["vIBSUF"] = (so_estado ? parte.v_ibs : do_estado).Json();
        reforma["vIBSMun"] = (so_estado ? Decimal() : do_municipio).Json();
    }
    if (!Texto(reforma, "vCBS").empty()) {
        reforma["vCBS"] = parte.v_cbs.Json();
    }
    if (!Texto(reforma, "vIS").empty()) {
        reforma["vIS"] = parte.v_is.Json();
    }
}

ClassImpostoDevolvido::Resumo ClassImpostoDevolvido::Copiar(const Grupo& det, const Parte& parte, Json& item) const
{
    for (const char* grupo : { "icms", "ipi", "pis", "cofins", "reforma" }) {
        CopiarGrupo(det, parte, grupo, item);
    }
    Resumo resumo;
    AcertarICMS(det, parte, item, resumo);
    AcertarIPI(parte, item, resumo);
    AcertarPisCofins(item);
    AcertarReforma(parte, item);
    return resumo;
}
