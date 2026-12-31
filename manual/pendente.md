# O que falta no manual

O manual está pausado desde 26/12/2026. Foi atualizado a pedido em 27/12/2026, em 29/12/2026 e em 31/12/2026, e continua pausado: só mude de novo quando o ivan pedir.
Até lá, cada etapa anota aqui, em poucas linhas, o que mudou para o usuário: a tela, o menu e o que ela faz de novo.

O manual já inclui tudo até 31/12/2026: os cadastros, o estoque, as notas fiscais (etapas 1 a 6 do emissor), o manifesto do destinatário e o financeiro (etapas 1 a 6).

## Mudanças

- **Inutilização de números** (31/12/2026): tela nova em Operações > Fiscais, com a permissão "Inutilizar os números de nota sem uso". O botão Números sem uso mostra os números da NF-e e da NFC-e que foram pulados ou ficaram de notas excluídas, com o prazo na Sefaz. Em Resolver, o ERP pede a inutilização à Sefaz ou, em AC, BA e SP, só guarda o motivo. Também dá para dizer que foram usados em outro programa. Enviar de novo repete um pedido sem resposta, e Salvar XML guarda o pedido homologado para o contador.
- **Notas fiscais** (31/12/2026): um aviso aparece no alto quando há números para inutilizar com o prazo no mês ou vencido, com o botão Ver os números. O aviso ao excluir uma nota com número muda conforme o estado, e a nota que muda de modelo, de empresa ou de série pega outro número.
- **Contingência da NF-e** (31/12/2026): quando a Sefaz do estado não responde, o ERP oferece emitir pela SVC, se o estado a tiver ligado, e a nota sai autorizada na hora. Também fica em Mais > Emitir em contingência. A nota que ficou sem resposta sai em uma cópia, com outro número, e um aviso no alto da tela lembra de conferir a primeira: o botão Conferir agora (ou Mais > Conferir as notas sem resposta) cancela a que a Sefaz tinha autorizado. O DANFE diz a contingência e o motivo.
- **Empresas** (31/12/2026): saiu o campo Forma de emissão, e o Testar Sefaz mostra se a contingência está ligada.

## Imagens

- As de `produto`, `gerar-grade`, `movimento-estoque`, `saldo-estoque`, `empresa`, `empresa-cadastro`, `nota`, `nota-item`, `nota-email`, `danfe`, `danfe-nfce`, `usuarios`, `manifesto`, `conta-corrente`, `plano-contas`, `conta-pagar`, `parcelas`, `pagar-contas`, `remanejar`, `extrato`, `conciliacao`, `fluxo-caixa` e `resultado` foram feitas no Linux. As outras são do Windows. Para o lançamento, refaça todas no mesmo sistema.
