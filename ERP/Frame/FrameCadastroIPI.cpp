#include "FrameCadastroIPI.h"
#include "FramePesquisaIPI.h"
#include "Util.h"
#include "Vigencia.h"

FrameCadastroIPI::FrameCadastroIPI(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "ipi", database)
{
    SetSize(FromDIP(wxSize(720, 380)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroIPI::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaIPI>(this, Database());
}

void FrameCadastroIPI::ConferirPeriodo(const Json& registro)
{
    const wxString ncm = TextoDoJson(registro.at("ncm").at("id"));
    if (!ncm.empty()) { // quem avisa e o campo requerido
        ConferirPeriodoLivre(*Database(), "ipi", "id_ncm = " + Database()->Escapar(ncm) + " AND COALESCE(ex, '') = " +
            Database()->Escapar(TextoDoJson(registro.at("ex"))), registro, L"deste NCM e desta exceção");
    }
}

void FrameCadastroIPI::AntesDeGravar(Json& registro)
{
    const wxString ex = TextoDoJson(registro.at("ex")).Strip(wxString::both), aliquota = TextoDoJson(registro.at("aliquota"));
    if (!ex.empty() && (ex.length() < 2 || !SoNumeros(ex))) {
        throw CampoException(L"O Ex tem 2 ou 3 números.", "/ex");
    }
    registro["ex"] = ex.utf8_string();
    if (registro.at("nao_tributado") == true) {
        if (!aliquota.empty()) {
            throw CampoException(L"O que não é tributado não tem alíquota. Deixe a alíquota vazia.", "/aliquota");
        }
    }
    else if (aliquota.empty()) {
        throw CampoException(L"Preencha a alíquota, ou marque que não é tributado.", "/aliquota");
    }
    else if (aliquota.StartsWith("-")) { // pode passar de 100, como a dos cigarros
        throw CampoException(L"A alíquota não pode ser negativa.", "/aliquota");
    }
    ConferirVigencia(registro.at("vigencia_inicio"), registro.at("vigencia_fim"), "/vigencia_fim");
    ConferirPeriodo(registro);
}

void FrameCadastroIPI::AntesDeRestaurar(const Json& registro)
{
    ConferirPeriodo(registro);
}
