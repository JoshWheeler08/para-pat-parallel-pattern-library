#include "ListNode.h"

#include <stdlib.h> 
#include <stdio.h>

void
destroyListNode(ListNode_t *this){
    free(this);
}

ListNode_t*
createListNode(void *payload, ListNode_t *next){
    ListNode_t *new_list_node = (ListNode_t *)malloc(sizeof(ListNode_t));
    if(new_list_node == NULL){
        fprintf(stderr, "createListNode(); malloc failed; \n");
        return NULL;
    }
    new_list_node->payload = payload;
    new_list_node->next = next;
    new_list_node->destroyListNode = destroyListNode;
    return new_list_node;
}