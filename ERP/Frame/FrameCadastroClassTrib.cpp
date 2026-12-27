#include "FrameCadastroClassTrib.h"
#include "FramePesquisaClassTrib.h"
#include "Vigencia.h"

FrameCadastroClassTrib::FrameCadastroClassTrib(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "cclasstrib", database)
{
    SetSize(FromDIP(wxSize(720, 380)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroClassTrib::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaClassTrib>(this, Database());
}

void FrameCadastroClassTrib::AntesDeGravar(Json& registro)
{
    ConferirVigencia(registro.at("vigencia_inicio"), registro.at("vigencia_fim"), "/vigencia_fim");
}
