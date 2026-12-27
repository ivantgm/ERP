#include "FrameCadastroVendedor.h"
#include "FramePesquisaVendedor.h"
#include "Util.h"

FrameCadastroVendedor::FrameCadastroVendedor(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "vendedor", database)
{
}

void FrameCadastroVendedor::AntesDeGravar(Json& registro)
{
    FrameCadastroPessoa::AntesDeGravar(registro);
    double comissao = 0; // com muitas casas, o valor vem como texto
    if (TextoDoJson(registro.at("comissao")).ToCDouble(&comissao) && (comissao < 0 || comissao > 100)) {
        throw CampoException(L"A comissão precisa ser de 0 a 100.", "/comissao");
    }
}

std::unique_ptr<FramePesquisa> FrameCadastroVendedor::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaVendedor>(this, Database());
}
