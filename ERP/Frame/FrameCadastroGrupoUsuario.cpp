#include "FrameCadastroGrupoUsuario.h"
#include "ClassUsuario.h"
#include "FramePesquisaGrupoUsuario.h"
#include "Util.h"

FrameCadastroGrupoUsuario::FrameCadastroGrupoUsuario(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "grupo_usuario", database)
{
    m_menu = new PanelMenu(PainelCliente(), PanelMenu::Uso::Grupo);
    AdicionarPainel(m_menu, "menu");
    SetSize(FromDIP(wxSize(720, 560)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroGrupoUsuario::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaGrupoUsuario>(this, Database());
}

void FrameCadastroGrupoUsuario::AoLer(Json& registro)
{
    // O menu do sistema pode ter mudado depois que o grupo foi gravado.
    registro["menu"] = ClassMenu::Ler(registro["menu"]);
}

void FrameCadastroGrupoUsuario::AoMudarModo(void)
{
    // Consulta tambem passa por aqui ao cancelar: volta o que estava gravado.
    if (GetModo() != Modo::Edicao) {
        const bool gravado = GetModo() == Modo::Consulta && TemRegistro();
        m_menu->SetMenu(gravado ? Registro()["menu"] : ClassMenu::Novo());
    }
    m_menu->PermitirEdicao(GetModo() != Modo::Consulta);
}

void FrameCadastroGrupoUsuario::AntesDeExcluir(const Json& registro)
{
    const int total = ClassUsuario(*Database()).TotalNoGrupo(TextoDoJson(registro["id"]));
    if (total > 0) {
        throw ERPException(wxString::Format(total == 1 ? L"Este grupo tem %d usuário. Troque o grupo dele antes de excluir." :
            L"Este grupo tem %d usuários. Troque o grupo deles antes de excluir.", total));
    }
}

void FrameCadastroGrupoUsuario::AntesDeGravar(Json& registro)
{
    registro["menu"] = m_menu->GetMenu();
}
