#include "FrameCadastroFornecedor.h"
#include "Decimal.h"
#include "FramePesquisaFornecedor.h"
#include "Util.h"
#include <set>

FrameCadastroFornecedor::FrameCadastroFornecedor(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "fornecedor", database)
{
    SetSize(wxSize(std::max(GetSize().x, FromDIP(900)), GetSize().y)); // com todas as abas
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroFornecedor::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaFornecedor>(this, Database());
}

void FrameCadastroFornecedor::AntesDeGravar(Json& registro)
{
    FrameCadastroPessoa::AntesDeGravar(registro);
    std::set<std::pair<wxString, wxString>> codigos;
    for (Json& item : registro.at("produtos")) {
        for (const char* campo : { "codigo", "unidade", "descricao" }) {
            item[campo] = TextoDoJson(item.at(campo)).Strip(wxString::both).utf8_string();
        }
        const wxString codigo = TextoDoJson(item.at("codigo")), unidade = TextoDoJson(item.at("unidade")), produto = TextoDoJson(item.at("produto").at("id"));
        const auto falha = [&](const wxString& mensagem) { return CampoException(wxString::Format(L"Código \"%s\": ", codigo) + mensagem, "/produtos"); };
        if (codigo.empty() || produto.empty()) {
            continue; // quem avisa e o campo requerido
        }
        if (!codigos.insert({ codigo.Lower(), unidade.Lower() }).second) {
            throw falha(unidade.empty() ? wxString(L"está mais de uma vez sem a unidade.") : wxString::Format(L"está mais de uma vez com a unidade %s.", unidade));
        }
        if (Decimal::DoJson(item.at("fator")).Sinal() <= 0) {
            throw falha(L"o fator precisa ser maior que zero.");
        }
        const DataSet dados = Database()->Execute("SELECT tipo, nome FROM produto WHERE id = " + Database()->Escapar(produto));
        if (!dados.linhas.empty() && (dados.linhas[0][0] == "K" || dados.linhas[0][0] == "C")) {
            throw falha(wxString::Format(L"\"%s\" é um kit ou um composto, que não é comprado. Escolha o produto que vem do fornecedor.", dados.linhas[0][1]));
        }
    }
}
