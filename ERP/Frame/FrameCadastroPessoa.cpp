#include "FrameCadastroPessoa.h"
#include "FramePesquisaPessoa.h"
#include "Util.h"
#include "Vigencia.h"

FrameCadastroPessoa::FrameCadastroPessoa(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "pessoa", database)
{
}

FrameCadastroPessoa::FrameCadastroPessoa(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, layout, database)
{
    SetSize(FromDIP(wxSize(820, 590)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroPessoa::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaPessoa>(this, Database());
}

std::unique_ptr<FramePesquisa> FrameCadastroPessoa::CriarPesquisaOrigem(void)
{
    return std::make_unique<FramePesquisaPessoa>(this, Database());
}

void FrameCadastroPessoa::AntesDeGravar(Json& registro)
{
    registro["ie"] = AcertarInscricao(registro.at("ie"), 2, 14, L"Inscrição estadual", "/ie");
    registro["suframa"] = AcertarInscricao(registro.at("suframa"), 8, 9, "Suframa", "/suframa");
    const wxString indicador = TextoDoJson(registro.at("indicador_ie"));
    const bool tem_ie = !TextoDoJson(registro.at("ie")).empty();
    if (indicador == "1" && !tem_ie) {
        throw CampoException(L"O contribuinte do ICMS precisa da inscrição estadual.", "/ie");
    }
    if (indicador == "2" && tem_ie) {
        throw CampoException(L"Quem é isento de inscrição não pode ter a inscrição estadual.", "/ie");
    }
}
