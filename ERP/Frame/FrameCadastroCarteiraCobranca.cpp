#include "FrameCadastroCarteiraCobranca.h"
#include "FramePesquisaCarteiraCobranca.h"
#include "Util.h"

FrameCadastroCarteiraCobranca::FrameCadastroCarteiraCobranca(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "carteira_cobranca", database)
{
    SetSize(FromDIP(wxSize(520, 260)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCarteiraCobranca::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCarteiraCobranca>(this, Database());
}

void FrameCadastroCarteiraCobranca::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
}
