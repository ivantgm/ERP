#pragma once

#include "ClassDatabase.h"
#include "ClassSQLite.h"
#include <optional>
#include <vector>

// Preferencias do programa neste computador, no estilo do registro do Windows: cada
// valor tem um caminho, com as partes separadas por barra invertida, um nome e um
// tipo. Ficam na tabela "registro" do config.db, que e sempre SQLite, mesmo com o ERP
// ligado a outro banco. Caminho e nome nao diferenciam maiusculas.
//
//   ClassRegistro registro(ClassRegistro::CaminhoUsuario(*database) + "\\Tela");
//   registro.GravarInteiro("Largura", 800);
//
// Nao guarde senhas aqui: os valores ficam em texto puro. As falhas sao informadas
// por DatabaseException. O config.db ja precisa existir (ClassConfig).
class ClassRegistro
{
public:
    explicit ClassRegistro(const wxString& caminho);

    // Conexoes\3\Usuarios\1: o que e de quem entrou no ERP por esta conexao. O
    // usuario 1 de um banco nao e o mesmo de outro.
    static wxString CaminhoUsuario(const ClassDatabase& database);
    // Conexoes\3: tudo o que e de uma conexao.
    static wxString CaminhoConexao(long long conexao);

    // Devolvem o padrao se o valor nao existir ou for de outro tipo.
    wxString LerTexto(const wxString& nome, const wxString& padrao = wxEmptyString);
    long long LerInteiro(const wxString& nome, long long padrao = 0);
    std::vector<wxString> LerLista(const wxString& nome);

    // Criam ou trocam o valor, e o tipo dele.
    void GravarTexto(const wxString& nome, const wxString& valor);
    void GravarInteiro(const wxString& nome, long long valor);
    void GravarLista(const wxString& nome, const std::vector<wxString>& valor);

    void Apagar(const wxString& nome);
    void ApagarTudo(void); // este caminho e os que estao dentro dele

private:
    ClassSQLite db;
    wxString caminho;

    std::optional<wxString> Ler(const wxString& nome, const wxString& tipo);
    void Gravar(const wxString& nome, const wxString& tipo, const wxString& valor);
};
