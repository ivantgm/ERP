#pragma once

#include "FileCtrl.h"
#include "Miniatura.h"

// Imagem guardada no banco, que aparece em cima dos botoes Escolher e Remover. A escolhida passa
// pela ClassImagem, que reduz as grandes.
class ImageCtrl : public FileCtrl
{
public:
    ImageCtrl(wxWindow* parent, const Campo& campo, const Json& valor);

    void SetLerArquivo(const FuncaoLerArquivo& funcao) override { m_miniatura->SetLerArquivo(funcao); }

protected:
    wxString Carregar(const wxString& arquivo) const override;
    void AoMudar(void) override;

private:
    Miniatura* m_miniatura;
};
