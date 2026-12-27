#pragma once

#include "FrameCadastro.h"

// Codigos fiscais das operacoes, com a tabela oficial ja incluida (ver DadosFiscais.h).
class FrameCadastroCFOP : public FrameCadastro
{
public:
    FrameCadastroCFOP(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
