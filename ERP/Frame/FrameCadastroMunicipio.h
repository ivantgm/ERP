#pragma once

#include "FrameCadastro.h"

// Municipios do Brasil, ligados ao estado pela sigla (uf.uf).
class FrameCadastroMunicipio : public FrameCadastro
{
public:
    FrameCadastroMunicipio(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
