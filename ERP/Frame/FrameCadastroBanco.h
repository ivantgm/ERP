#pragma once

#include "FrameCadastro.h"

// Bancos e instituicoes de pagamento, com o numero e o ISPB.
class FrameCadastroBanco : public FrameCadastro
{
public:
    FrameCadastroBanco(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
