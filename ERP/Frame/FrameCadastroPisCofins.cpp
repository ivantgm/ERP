#include "FrameCadastroPisCofins.h"
#include "FramePesquisaPisCofins.h"
#include "Util.h"
#include "Vigencia.h"

FrameCadastroPisCofins::FrameCadastroPisCofins(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "pis_cofins", database)
{
    SetSize(FromDIP(wxSize(800, 640)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroPisCofins::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaPisCofins>(this, Database());
}

void FrameCadastroPisCofins::ConferirPeriodo(const Json& registro)
{
    ConferirPeriodoLivre(*Database(), "pis_cofins", "tabela = " + Database()->Escapar(TextoDoJson(registro.at("tabela"))) +
        " AND codigo = " + Database()->Escapar(TextoDoJson(registro.at("codigo"))), registro, L"deste código");
}

void FrameCadastroPisCofins::AntesDeGravar(Json& registro)
{
    registro["ncm"] = AcertarNCMs(registro.at("ncm"), "/ncm");
    ConferirPercentuais(registro, { { "/aliq_pis", "PIS %" }, { "/aliq_cofins", "Cofins %" } });
    for (const char* campo : { "/valor_pis", "/valor_cofins" }) {
        if (TextoDoJson(registro.at(Json::json_pointer(campo))).StartsWith("-")) {
            throw CampoException(L"O valor por unidade não pode ser negativo.", campo);
        }
    }
    ConferirVigencia(registro.at("vigencia_inicio"), registro.at("vigencia_fim"), "/vigencia_fim");
    ConferirPeriodo(registro);
}

void FrameCadastroPisCofins::AntesDeRestaurar(const Json& registro)
{
    ConferirPeriodo(registro);
}
