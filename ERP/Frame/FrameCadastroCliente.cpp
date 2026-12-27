#include "FrameCadastroCliente.h"
#include "FramePesquisaCliente.h"
#include "Util.h"
#include <set>

FrameCadastroCliente::FrameCadastroCliente(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "cliente", database)
{
}

void FrameCadastroCliente::AntesDeGravar(Json& registro)
{
    FrameCadastroPessoa::AntesDeGravar(registro);
    const wxString cliente = TextoDoJson(registro.at("id"));
    std::set<wxString> pessoas;
    for (const Json& dependente : registro.at("dependentes")) {
        const Json& pessoa = dependente.at("pessoa");
        const wxString codigo = TextoDoJson(pessoa.at("id"));
        if (codigo.empty()) {
            continue; // quem avisa e o campo requerido
        }
        if (codigo == cliente) {
            throw CampoException(L"O cliente não pode ser dependente dele mesmo.", "/dependentes");
        }
        if (!pessoas.insert(codigo).second) {
            throw CampoException(wxString::Format(L"\"%s\" está mais de uma vez nos dependentes.",
                TextoDoJson(pessoa.at("nome"))), "/dependentes");
        }
    }
}

std::unique_ptr<FramePesquisa> FrameCadastroCliente::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCliente>(this, Database());
}
