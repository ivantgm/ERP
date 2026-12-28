#include "FrameCadastroAliquotaIBSCBS.h"
#include "FramePesquisaAliquotaIBSCBS.h"
#include "Util.h"
#include "Vigencia.h"

FrameCadastroAliquotaIBSCBS::FrameCadastroAliquotaIBSCBS(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "aliquota_ibs_cbs", database)
{
    SetSize(FromDIP(wxSize(680, 390)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroAliquotaIBSCBS::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaAliquotaIBSCBS>(this, Database());
}

void FrameCadastroAliquotaIBSCBS::ConferirPeriodo(const Json& registro)
{
    const wxString municipio = TextoDoJson(registro.at("municipio").at("id"));
    ConferirPeriodoLivre(*Database(), "aliquota_ibs_cbs",
        "COALESCE(uf, '') = " + Database()->Escapar(TextoDoJson(registro.at("uf"))) + " AND " +
        (municipio.empty() ? wxString("id_municipio IS NULL") : "id_municipio = " + Database()->Escapar(municipio)),
        registro, L"do mesmo lugar");
}

void FrameCadastroAliquotaIBSCBS::AntesDeGravar(Json& registro)
{
    ConferirPercentuais(registro, { { "/aliq_ibs_uf", "IBS do estado" }, { "/aliq_ibs_mun", L"IBS do município" }, { "/aliq_cbs", "CBS" } });
    ConferirVigencia(registro.at("vigencia_inicio"), registro.at("vigencia_fim"), "/vigencia_fim");
    const Json& municipio = registro.at("municipio");
    if (!TextoDoJson(municipio.at("id")).empty()) {
        const wxString uf = TextoDoJson(registro.at("uf"));
        if (!uf.empty() && uf != TextoDoJson(municipio.at("uf"))) {
            throw CampoException(L"O município não é do estado escolhido.", "/municipio");
        }
        registro["uf"] = municipio.at("uf");
    }
    ConferirPeriodo(registro);
}

void FrameCadastroAliquotaIBSCBS::AntesDeRestaurar(const Json& registro)
{
    ConferirPeriodo(registro);
}
