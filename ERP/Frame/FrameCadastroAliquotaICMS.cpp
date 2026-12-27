#include "FrameCadastroAliquotaICMS.h"
#include "FramePesquisaAliquotaICMS.h"
#include "Util.h"
#include "Vigencia.h"

FrameCadastroAliquotaICMS::FrameCadastroAliquotaICMS(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "aliquota_icms_uf", database)
{
    SetSize(FromDIP(wxSize(560, 280)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroAliquotaICMS::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaAliquotaICMS>(this, Database());
}

void FrameCadastroAliquotaICMS::ConferirPeriodo(const Json& registro)
{
    ConferirPeriodoLivre(*Database(), "aliquota_icms_uf",
        "uf = " + Database()->Escapar(TextoDoJson(registro.at("uf"))), registro, L"deste estado");
}

void FrameCadastroAliquotaICMS::AntesDeGravar(Json& registro)
{
    ConferirPercentuais(registro, { { "/aliq_interna", L"Alíquota interna" }, { "/aliq_fcp", "FCP" } });
    ConferirVigencia(registro.at("vigencia_inicio"), registro.at("vigencia_fim"), "/vigencia_fim");
    ConferirPeriodo(registro);
}

void FrameCadastroAliquotaICMS::AntesDeRestaurar(const Json& registro)
{
    ConferirPeriodo(registro);
}
