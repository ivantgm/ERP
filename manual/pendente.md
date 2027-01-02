# O que falta no manual

O manual está pausado desde 26/12/2026. Foi atualizado a pedido em 27/12/2026, em 29/12/2026, em 31/12/2026 e em 02/01/2027, e continua pausado: só mude de novo quando o ivan pedir.
Até lá, cada etapa anota aqui, em poucas linhas, o que mudou para o usuário: a tela, o menu e o que ela faz de novo.

O manual já inclui tudo até 02/01/2027: os cadastros, o estoque, as compras (entrada, conferência e devolução), as notas fiscais (com a nota complementar, a contingência da NF-e e a inutilização), o manifesto do destinatário e o financeiro (com as condições de pagamento).

## Mudanças

- **Operações > Compras > Pedido de compra** (novo, permissão `pedido_compra`): registra o que foi combinado com o fornecedor, com os itens, os valores e impostos previstos, a transportadora, a condição de pagamento e as observações. Não mexe no estoque nem nas contas a pagar.
  - Item: último preço pago e o último deste fornecedor, entrega própria e entregas programadas em partes.
  - Aba Financeiro: parcelas previstas, calculadas pelas entregas e pela condição de pagamento.
  - Botões Duplicar e Anexos (arquivos de até 10 MB). O botão mostra a quantidade, e o mesmo arquivo não entra duas vezes no pedido.
  - Localizar: filtros por situação, fornecedor, produto e período do pedido ou da entrega.
  - Imprimir e E-mail: o pedido em PDF. O e-mail sai pela conta da empresa, e o pedido passa para Enviado.
  - Editar um pedido enviado (permissão `alterar_pedido_enviado`) faz uma revisão, e um aviso fica na tela até ela ser enviada.
  - Botão Mais: Marcar como enviado, Confirmação do fornecedor, Cancelar (o pedido ou alguns itens) e Reabrir (permissão `cancelar_pedido`), e Histórico, com o PDF de cada envio.
  - Aba Envio: revisão, revisão enviada, confirmação, número do pedido no fornecedor e motivo do cancelamento.
  - Botão Gerar entrada: começa a entrada de compra com o que falta chegar. No pedido em digitação, oferece marcar como enviado antes. As colunas Recebido e Falta mostram o saldo de cada item, e Mais > Entradas lista as compras do pedido. Depois de receber uma parte, Cancelar cancela só o que falta.
- **Operações > Compras > Entrada de compra**: coluna Pedido nos itens e botão Pedidos, para dizer de que pedido é cada item. Ao importar a nota, o ERP liga sozinho o pedido que ela cita (xPed). Se ela não cita, e há pedido aberto com os mesmos produtos, a tela de ligação abre com uma proposta.
  - Efetivar mostra quanto cada pedido recebe e quanto ainda falta. Estornar devolve o saldo ao pedido.

## Imagens

- As de `produto`, `fornecedor`, `compra`, `compra-item`, `conferencia`, `conferencia-diferencas`, `efetivar-compra`, `devolucao-compra`, `nota-complementar`, `numeros-sem-uso`, `condicao-pagamento`, `gerar-grade`, `movimento-estoque`, `saldo-estoque`, `empresa`, `empresa-cadastro`, `nota`, `nota-item`, `nota-email`, `danfe`, `danfe-nfce`, `usuarios`, `manifesto`, `conta-corrente`, `plano-contas`, `conta-pagar`, `parcelas`, `pagar-contas`, `remanejar`, `extrato`, `conciliacao`, `fluxo-caixa` e `resultado` foram feitas no Linux. As outras são do Windows. Para o lançamento, refaça todas no mesmo sistema.
