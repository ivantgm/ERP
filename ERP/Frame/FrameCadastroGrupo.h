#pragma once

#include "FrameCadastro.h"

// Grupos para classificar os registros dos outros cadastros. O campo "cadastro" diz em
// quais deles o grupo e usado: cada cadastro e um bit, na ordem das "flags" de
// layouts/grupo.struct.json. Cadastro novo entra no fim da lista, ate 32; a ordem dos
// que ja existem nao muda, porque os grupos gravados dependem dela.
//
// O campo so filtra as opcoes de quem escolhe um grupo. Desmarcar um cadastro e livre,
// e o registro que ja usa o grupo continua com ele.
//
// Os grupos de usuarios sao outro cadastro (FrameCadastroGrupoUsuario).
class FrameCadastroGrupo : public FrameCadastro
{
public:
    FrameCadastroGrupo(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
