#include "FrameCadastroLocalEstoque.h"
#include "ClassEstoque.h"
#include "FramePesquisaLocalEstoque.h"
#include "Util.h"

FrameCadastroLocalEstoque::FrameCadastroLocalEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "local_estoque", database)
{
    SetSize(FromDIP(wxSize(620, 300)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroLocalEstoque::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaLocalEstoque>(this, Database());
}

void FrameCadastroLocalEstoque::AoIniciar(Json& registro)
{
    const DataSet dados = Database()->Execute("SELECT id_pessoa FROM empresa WHERE u_delete IS NULL LIMIT 2");
    if (dados.linhas.size() == 1) { // com uma so, nao ha o que escolher
        Cadastro().PorColuna(registro, { "id_empresa", dados.linhas[0][0] });
    }
}

void FrameCadastroLocalEstoque::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
}

void FrameCadastroLocalEstoque::AntesDeExcluir(const Json& registro)
{
    const wxString saldo = ClassEstoque(*Database()).OndeTemSaldo("local_estoque", TextoDoJson(registro.at("id")));
    if (!saldo.empty()) {
        throw ERPException(wxString::Format(L"Este local não pode ser excluído, porque ainda tem estoque: %s.\n\n"
            L"Transfira para outro local antes, ou só desmarque Ativo.", saldo));
    }
}
