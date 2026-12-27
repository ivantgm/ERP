#pragma once

#include "FrameCadastro.h"

// Estados do Brasil. As outras tabelas se ligam a eles pela sigla, no campo uf, e
// nao pelo id.
class FrameCadastroUF : public FrameCadastro
{
public:
    FrameCadastroUF(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;

private:
    int TotalMunicipios(const Json& registro);
};
