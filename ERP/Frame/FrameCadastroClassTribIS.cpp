#include "FrameCadastroClassTribIS.h"
#include "FramePesquisaClassTribIS.h"
#include "Vigencia.h"

FrameCadastroClassTribIS::FrameCadastroClassTribIS(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "cclasstrib_is", database)
{
    SetSize(FromDIP(wxSize(720, 320)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroClassTribIS::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaClassTribIS>(this, Database());
}

void FrameCadastroClassTribIS::AntesDeGravar(Json& registro)
{
    ConferirVigencia(registro.at("vigencia_inicio"), registro.at("vigencia_fim"), "/vigencia_fim");
}
