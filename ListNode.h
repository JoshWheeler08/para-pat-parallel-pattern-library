/*
 * General ListNode interface
*/


#ifndef _list_node_
#define _list_node_

typedef struct listNode_t {
  void *payload;
  struct listNode_t *next;
  void (*destroyListNode)(struct listNode_t* this);
}ListNode_t;

ListNode_t* createListNode(void *payload, ListNode_t *next);

#endif