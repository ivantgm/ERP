#include "FrameCadastroProdutoFamilia.h"
#include "ClassUsuario.h"
#include "FrameGrade.h"
#include "FramePesquisaProdutoFamilia.h"
#include "Util.h"

FrameCadastroProdutoFamilia::FrameCadastroProdutoFamilia(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "produto_familia", database)
{
    SetSize(FromDIP(wxSize(720, 420)));
    AdicionarBotao("Gerar gra&de", wxART_LIST_VIEW, [this] { GerarGrade(); });
    CentreOnParent();
}

void FrameCadastroProdutoFamilia::GerarGrade(void)
{
    if (!ClassUsuario(*Database()).Pode("produtos")) {
        throw ERPException(L"Seu usuário não tem acesso ao cadastro de produtos.");
    }
    FrameGrade(this, Database(), TextoDoJson(Registro().at("id"))).ShowModal();
}

std::unique_ptr<FramePesquisa> FrameCadastroProdutoFamilia::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaProdutoFamilia>(this, Database());
}

void FrameCadastroProdutoFamilia::AntesDeGravar(Json& registro)
{
    const wxString opcoes[] = { TextoDoJson(registro.at("opcao_1")).Strip(wxString::both),
        TextoDoJson(registro.at("opcao_2")).Strip(wxString::both), TextoDoJson(registro.at("opcao_3")).Strip(wxString::both) };
    for (int i = 1; i < 3; i++) {
        const std::string campo = "/opcao_" + std::to_string(i + 1);
        if (!opcoes[i].empty() && opcoes[i - 1].empty()) {
            throw CampoException(wxString::Format(L"Preencha a opção %d antes da opção %d.", i, i + 1), "/opcao_" + std::to_string(i));
        }
        for (int j = 0; j < i; j++) {
            if (!opcoes[i].empty() && SemAcentos(opcoes[i]) == SemAcentos(opcoes[j])) {
                throw CampoException(wxString::Format(L"A opção \"%s\" está repetida.", opcoes[i]), campo);
            }
        }
    }
}
