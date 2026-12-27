#include "FrameCadastroUF.h"
#include "FramePesquisaUF.h"
#include "Util.h"

FrameCadastroUF::FrameCadastroUF(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "uf", database)
{
    SetSize(FromDIP(wxSize(520, 240)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroUF::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaUF>(this, Database());
}

int FrameCadastroUF::TotalMunicipios(const Json& registro)
{
    int total = 0;
    Database()->Execute("SELECT COUNT(*) FROM municipio WHERE u_delete IS NULL AND uf = " +
        Database()->Escapar(TextoDoJson(registro.at("uf")))).linhas[0][0].ToInt(&total);
    return total;
}

void FrameCadastroUF::AntesDeGravar(Json& registro)
{
    if (GetModo() != Modo::Edicao || registro.at("uf") == Registro().at("uf")) {
        return;
    }
    if (const int total = TotalMunicipios(Registro())) {
        throw CampoException(wxString::Format(L"A sigla não pode mudar: %d município(s) usam \"%s\".",
            total, TextoDoJson(Registro().at("uf"))), "/uf");
    }
}

void FrameCadastroUF::AntesDeExcluir(const Json& registro)
{
    if (const int total = TotalMunicipios(registro)) {
        throw ERPException(wxString::Format(L"Este estado não pode ser excluído: ele tem %d município(s).", total));
    }
}
