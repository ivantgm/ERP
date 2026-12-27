#include "FrameCadastroEmpresa.h"
#include "FramePesquisaEmpresa.h"
#include "Util.h"
#include "Vigencia.h"
#include <set>

using Json = FrameCadastroEmpresa::Json;

static const Json::json_pointer CAMPO_PFX("/fiscal/pfx");
static const Json::json_pointer CAMPO_SENHA("/fiscal/senha_pfx");
static const Json::json_pointer CAMPO_CRT("/fiscal/crt");
static const Json::json_pointer CAMPO_REGIME("/fiscal/regime_ibs_cbs");
static const Json::json_pointer LISTA_SIMPLES("/fiscal/simples");
static const Json::json_pointer LISTA_IE_ST("/fiscal/ie_st");

FrameCadastroEmpresa::FrameCadastroEmpresa(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "empresa", database)
{
    SetSize(FromDIP(wxSize(860, 700))); // a aba Fiscal tem os campos e mais duas listas
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroEmpresa::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaEmpresa>(this, Database());
}

void FrameCadastroEmpresa::AoMudarModo(void)
{
    if (GetModo() == Modo::Edicao && !TextoDoJson(Registro().at(CAMPO_PFX)).empty()) {
        Formulario()->SetTextoVazio(CAMPO_SENHA, L"(sem mudar)");
    }
}

void FrameCadastroEmpresa::AntesDeGravar(Json& registro)
{
    FrameCadastroPessoa::AntesDeGravar(registro);
    for (const char* campo : { "numero_ult_nfe", "serie_nfe", "numero_ult_nfce", "serie_nfce" }) {
        const Json::json_pointer caminho = Json::json_pointer("/fiscal") / campo;
        if (TextoDoJson(registro.at(caminho)).StartsWith("-")) {
            throw CampoException(L"O número e a série não podem ser negativos.", caminho.to_string());
        }
    }
    ConferirRegime(registro);
    ConferirListas(registro);
    // A senha e do certificado: sem ele, nao fica nenhuma.
    if (TextoDoJson(registro.at(CAMPO_PFX)).empty()) {
        if (!TextoDoJson(registro.at(CAMPO_SENHA)).empty()) {
            throw CampoException(L"Escolha o arquivo do certificado, ou apague a senha dele.", CAMPO_PFX.to_string());
        }
        registro.at(CAMPO_SENHA) = nullptr;
    }
}

void FrameCadastroEmpresa::ConferirRegime(const Json& registro) const
{
    const wxString crt = TextoDoJson(registro.at(CAMPO_CRT)), regime = TextoDoJson(registro.at(CAMPO_REGIME));
    if (regime.empty()) {
        return;
    }
    const bool simples = crt == "1" || crt == "2";
    if (regime == "1" ? !simples : crt != "3") { // NT 2026.005, tpRegimeIBSCBS
        throw CampoException(regime == "1" ? L"O regime híbrido do IBS e da CBS é só da empresa do Simples Nacional." :
            L"A opção pelo Simples pendente é só da empresa do Regime Normal.", CAMPO_REGIME.to_string());
    }
}

void FrameCadastroEmpresa::ConferirListas(Json& registro) const
{
    std::set<std::pair<wxString, wxString>> meses;
    for (Json& item : registro.at(LISTA_SIMPLES)) {
        const wxString mes = TextoDoJson(item.at("competencia")).Left(7); // "2027-03"
        if (mes.empty()) {
            continue; // quem avisa e o campo requerido
        }
        item["competencia"] = (mes + "-01").utf8_string();
        if (!meses.insert({ mes, TextoDoJson(item.at("ativ_sn")) }).second) {
            throw CampoException(wxString::Format(L"Os percentuais do Simples de %s estão repetidos para a mesma atividade.",
                mes.Mid(5) + "/" + mes.Left(4)), LISTA_SIMPLES.to_string());
        }
        try {
            ConferirPercentuais(item, { { "/aliq_cred_icms", L"Crédito de ICMS" }, { "/aliq_ibs", "IBS" }, { "/aliq_cbs", "CBS" } });
        }
        catch (const CampoException& e) {
            throw CampoException(e.Mensagem(), LISTA_SIMPLES.to_string());
        }
    }
    std::set<wxString> estados;
    for (Json& item : registro.at(LISTA_IE_ST)) {
        const wxString uf = TextoDoJson(item.at("uf"));
        item["ie"] = AcertarInscricao(item.at("ie"), 2, 14, wxString::Format(L"Inscrição de ST em %s", uf), LISTA_IE_ST.to_string());
        if (!uf.empty() && !estados.insert(uf).second) {
            throw CampoException(wxString::Format(L"A inscrição de ST em %s está repetida.", uf), LISTA_IE_ST.to_string());
        }
    }
}
