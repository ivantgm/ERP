#pragma once

#include "ClassDatabase.h"
#include "ClassMenu.h"
#include <memory>

struct Usuario
{
    long long id = 0;
    wxString login;
    bool administrador = false;
    std::set<std::string> permissoes; // chaves do menu; o administrador pode tudo

    bool Pode(const std::string& chave) const { return administrador || permissoes.count(chave) > 0; }
};

// Quem entrou e em qual conexao.
struct Sessao
{
    wxString conexao;
    std::shared_ptr<ClassDatabase> database;
    Usuario usuario;
};

// Usuarios do ERP, na tabela "usuario" do banco conectado. O banco precisa
// estar atualizado (ClassAtualizacao). Usuario excluido nao entra nem conta.
class ClassUsuario
{
public:
    explicit ClassUsuario(ClassDatabase& database) : database(database) {}

    // Lanca UsuarioException se o login ou a senha nao conferirem.
    Usuario Autenticar(const wxString& login, const wxString& senha);

    // Quem esta usando o banco pode usar este item do menu? Le as permissoes de agora.
    bool Pode(const std::string& chave);

    // O login e gravado e comparado sempre assim: em minusculas e sem espacos nas pontas.
    static wxString NormalizarLogin(const wxString& login);

    // Permissoes do grupo com os ajustes do usuario, como em ClassMenu::Herdar().
    // Sem grupo fica tudo desabilitado; o de um grupo excluido continua valendo.
    ClassMenu::Json Permissoes(const wxString& id_grupo, const ClassMenu::Json& ajustes);

    // Nome de quem fez algo, mesmo que ja tenha sido excluido.
    wxString Nome(const wxString& id);

    int TotalNoGrupo(const wxString& id_grupo);
    // true se o unico usuario do banco for um administrador.
    bool SoTemAdministrador(void);
    // true se houver outro administrador alem deste usuario.
    bool TemOutroAdministrador(const wxString& id);

private:
    ClassDatabase& database;
};
