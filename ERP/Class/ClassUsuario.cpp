#include "ClassUsuario.h"
#include "Util.h"

using Json = ClassMenu::Json;

static Json LerJsonDoBanco(const wxString& texto)
{
    const Json json = texto.empty() ? Json() : Json::parse(texto.utf8_string(), nullptr, false);
    if (json.is_discarded()) {
        throw ERPException(L"As permissões gravadas no banco não são um JSON válido.");
    }
    return json;
}

// Os bancos diferem na forma de comparar maiusculas.
wxString ClassUsuario::NormalizarLogin(const wxString& login)
{
    return login.Strip(wxString::both).Lower();
}

Usuario ClassUsuario::Autenticar(const wxString& login, const wxString& senha)
{
    const DataSet dados = database.Execute(
        "SELECT id, login, senha, administrador, id_grupo_usuario, menu FROM usuario WHERE u_delete IS NULL AND login = " +
        database.Escapar(NormalizarLogin(login)));
    if (dados.linhas.empty() || !ConferirSenha(senha, dados.linhas[0][2])) {
        throw UsuarioException(L"Usuário ou senha inválidos.");
    }

    Usuario usuario;
    dados.linhas[0][0].ToLongLong(&usuario.id);
    usuario.login = dados.linhas[0][1];
    usuario.administrador = dados.linhas[0][3] == "1";
    if (!usuario.administrador) {
        usuario.permissoes = ClassMenu::Habilitados(Permissoes(dados.linhas[0][4], LerJsonDoBanco(dados.linhas[0][5])));
    }
    return usuario;
}

bool ClassUsuario::Pode(const std::string& chave)
{
    const DataSet dados = database.Execute("SELECT administrador, id_grupo_usuario, menu FROM usuario WHERE u_delete IS NULL AND id = " +
        wxString::Format("%lld", database.Usuario()));
    return !dados.linhas.empty() && (dados.linhas[0][0] == "1" ||
        ClassMenu::Habilitados(Permissoes(dados.linhas[0][1], LerJsonDoBanco(dados.linhas[0][2]))).count(chave) > 0);
}

Json ClassUsuario::Permissoes(const wxString& id_grupo, const Json& ajustes)
{
    Json grupo;
    const DataSet dados = database.Execute(
        "SELECT menu FROM grupo_usuario WHERE id = " + database.Escapar(id_grupo));
    if (!dados.linhas.empty()) {
        grupo = ClassMenu::Ler(LerJsonDoBanco(dados.linhas[0][0]));
    }
    return ClassMenu::Herdar(grupo, ajustes);
}

wxString ClassUsuario::Nome(const wxString& id)
{
    const DataSet dados = database.Execute("SELECT nome FROM usuario WHERE id = " + database.Escapar(id));
    return dados.linhas.empty() ? wxString::Format(L"usuário %s", id) : dados.linhas[0][0];
}

int ClassUsuario::TotalNoGrupo(const wxString& id_grupo)
{
    int total = 0;
    database.Execute("SELECT COUNT(*) FROM usuario WHERE u_delete IS NULL AND id_grupo_usuario = " +
        database.Escapar(id_grupo)).linhas[0][0].ToInt(&total);
    return total;
}

bool ClassUsuario::SoTemAdministrador(void)
{
    const DataSet dados = database.Execute("SELECT administrador FROM usuario WHERE u_delete IS NULL LIMIT 2");
    return dados.linhas.size() == 1 && dados.linhas[0][0] == "1";
}

bool ClassUsuario::TemOutroAdministrador(const wxString& id)
{
    return !database.Execute("SELECT 1 FROM usuario WHERE u_delete IS NULL AND administrador = 1 AND id <> " +
        database.Escapar(id) + " LIMIT 1").linhas.empty();
}
