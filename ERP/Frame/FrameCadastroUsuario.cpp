#include "FrameCadastroUsuario.h"
#include "FramePesquisaUsuario.h"
#include "Util.h"

using Json = FrameCadastro::Json;

static const Json::json_pointer CAMPO_GRUPO("/id_grupo_usuario");
static const Json::json_pointer CAMPO_ADMINISTRADOR("/administrador");
static const Json::json_pointer CAMPO_SENHA("/senha");

FrameCadastroUsuario::FrameCadastroUsuario(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const Usuario& atual)
    : FrameCadastro(parent, "usuario", database), atual(atual)
{
    m_menu = new PanelMenu(PainelCliente(), PanelMenu::Uso::Usuario);
    AdicionarPainel(m_menu, "menu");
    SetSize(FromDIP(wxSize(760, 640)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroUsuario::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaUsuario>(this, Database());
}

void FrameCadastroUsuario::AoLer(Json& registro)
{
    // No banco ficam so os ajustes; na tela, a arvore toda.
    registro["menu"] = ClassUsuario(*Database()).Permissoes(TextoDoJson(registro[CAMPO_GRUPO]), registro["menu"]);
}

void FrameCadastroUsuario::AoMudarModo(void)
{
    if (GetModo() == Modo::Novo || !TemRegistro()) {
        m_menu->SetMenu(ClassMenu::Herdar(Json(), Json()));
    }
    else {
        m_menu->SetMenu(Registro()["menu"]);
    }
    m_menu->PermitirEdicao(GetModo() != Modo::Consulta);

    grupo = TextoDoJson(Formulario()->LerCampo(CAMPO_GRUPO));
    if (GetModo() == Modo::Edicao) {
        Formulario()->SetTextoVazio(CAMPO_SENHA, L"(sem mudar)");
    }
    if (!atual.administrador) {
        Formulario()->Bloquear(CAMPO_ADMINISTRADOR);
    }
    Formulario()->AoAlterar([this] { OnAlterar(); }); // o formulario e refeito a cada registro
    MostrarObservacao();
}

void FrameCadastroUsuario::OnAlterar(void)
{
    if (GetModo() == Modo::Consulta) {
        return;
    }
    // Depois que a lista fechar: a pergunta tira o foco dela, que avisaria a
    // mesma troca de novo.
    if (!trocando && TextoDoJson(Formulario()->LerCampo(CAMPO_GRUPO)) != grupo) {
        trocando = true;
        CallAfter([this] {
            TrocarGrupo();
            trocando = false;
            MostrarObservacao();
        });
    }
    MostrarObservacao();
}

void FrameCadastroUsuario::TrocarGrupo(void)
{
    const wxString novo = TextoDoJson(Formulario()->LerCampo(CAMPO_GRUPO));
    if (GetModo() == Modo::Consulta || novo == grupo) {
        return;
    }
    try {
        // Sem grupo antes, nao ha o que perder.
        const bool trocar = grupo.empty() || wxMessageBox(
            L"Ao trocar o grupo, as permissões deste usuário serão substituídas pelas do novo grupo, "
            L"inclusive o que foi ajustado nele.\n\nDeseja trocar?",
            L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES;
        if (trocar) {
            m_menu->SetMenu(ClassUsuario(*Database()).Permissoes(novo, Json()));
            grupo = novo;
            return;
        }
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
    Formulario()->EscolherOpcao(CAMPO_GRUPO, grupo.utf8_string());
}

void FrameCadastroUsuario::MostrarObservacao(void)
{
    const bool vazio = GetModo() == Modo::Consulta && !TemRegistro();
    wxString texto;
    if (!vazio && Formulario()->LerCampo(CAMPO_ADMINISTRADOR) == true) {
        texto = L"O administrador tem acesso a tudo. As permissões abaixo só valem se ele deixar de ser administrador.";
    }
    else if (!vazio && grupo.empty()) {
        texto = L"Escolha um grupo para o usuário herdar as permissões dele.";
    }
    m_menu->SetObservacao(texto);
}

void FrameCadastroUsuario::AntesDeGravar(Json& registro)
{
    const bool administrador = registro[CAMPO_ADMINISTRADOR] == true;
    const bool era = GetModo() == Modo::Edicao && Registro().at(CAMPO_ADMINISTRADOR) == true;
    if ((administrador || era) && !atual.administrador) {
        throw ERPException(L"Só um administrador pode criar ou alterar outro administrador.");
    }
    if (era && !administrador && !ClassUsuario(*Database()).TemOutroAdministrador(TextoDoJson(registro["id"]))) {
        throw CampoException(L"Este é o único administrador, então ele precisa continuar sendo.", CAMPO_ADMINISTRADOR.to_string());
    }
    if (!administrador && TextoDoJson(registro[CAMPO_GRUPO]).empty()) {
        throw CampoException(L"Escolha o grupo do usuário. Só um administrador pode ficar sem grupo.", CAMPO_GRUPO.to_string());
    }
    registro["login"] = ClassUsuario::NormalizarLogin(TextoDoJson(registro["login"])).utf8_string();
    registro["menu"] = ClassMenu::Ajustes(m_menu->GetMenu());
}

void FrameCadastroUsuario::AntesDeRestaurar(const Json& registro)
{
    if (registro.at(CAMPO_ADMINISTRADOR) == true && !atual.administrador) {
        throw ERPException(L"Só um administrador pode restaurar outro administrador.");
    }
}

void FrameCadastroUsuario::AntesDeExcluir(const Json& registro)
{
    const wxString id = TextoDoJson(registro.at("id"));
    if (id == wxString::Format("%lld", atual.id)) {
        throw ERPException(L"Você não pode excluir o usuário com que entrou.");
    }
    if (registro.at(CAMPO_ADMINISTRADOR) == true) {
        if (!atual.administrador) {
            throw ERPException(L"Só um administrador pode excluir outro administrador.");
        }
        if (!ClassUsuario(*Database()).TemOutroAdministrador(id)) {
            throw ERPException(L"Este é o único administrador e não pode ser excluído.");
        }
    }
}
