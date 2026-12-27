#pragma once

#include "FrameCadastro.h"

// Aliquota interna padrao do ICMS em cada estado, por periodo. Serve a venda dentro do estado e ao DIFAL.
class FrameCadastroAliquotaICMS : public FrameCadastro
{
public:
    FrameCadastroAliquotaICMS(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // Outro registro do estado no mesmo periodo deixaria duvida sobre qual vale.
    void ConferirPeriodo(const Json& registro);
};
