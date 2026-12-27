#pragma once

#include "FrameCadastro.h"

// Familias de produtos: o nome e a descricao comuns aos que so mudam na cor, no tamanho ou em
// outra opcao. Nao confunda com a familia tributaria. O botao Gerar grade cria os produtos (ver
// FrameGrade).
class FrameCadastroProdutoFamilia : public FrameCadastro
{
public:
    FrameCadastroProdutoFamilia(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;

private:
    void GerarGrade(void);
};
