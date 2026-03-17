
#include "tinyos.h"
#include "kernel_sched.h"
#include "kernel_proc.h"
#include "util.h"
#include "kernel_cc.h"
#include "kernel_streams.h"

/** 
  @brief Create a new thread in the current process.
  */

void start_sub_thread(){
       int exitval;

       TCB* curr_thread=cur_thread();

       Task call = curr_thread->ptcb->task;
       int argl = curr_thread->ptcb->argl;
       void* args = curr_thread->ptcb->args;

       exitval= call(argl, args);
       sys_ThreadExit(exitval);
}


Tid_t sys_CreateThread(Task task, int argl, void* args)
{
  if(task == NULL){
	    return NOTHREAD;
  }
  TCB* new_tcb = spawn_thread(CURPROC, start_sub_thread);

  CURPROC->thread_count++;

  //new ptcb for the thread
  PTCB* new_ptcb = (PTCB*)xmalloc(sizeof(PTCB));

  //syndesi tou PTCB me to PCB kai TCB 
  new_ptcb->tcb = new_tcb;
  new_tcb->ptcb = new_ptcb;

  //initialize ptcb
  new_ptcb->task = task;
  new_ptcb->refcount = 0;
  new_ptcb->exited = 0;
  new_ptcb->detached = 0;
  new_ptcb->exit_cv = COND_INIT;

  new_ptcb->argl = argl;
  new_ptcb->args = args;

  //initialize the rlnode of ptcb
  rlnode_init(&(new_ptcb->ptcb_list_node),new_ptcb);

  //push the ptcb to the process list
  rlist_push_back(&(CURPROC->ptcb_list), & (new_ptcb->ptcb_list_node));
  
  wakeup(new_tcb);
  return (Tid_t) new_ptcb;

}

/**
  @brief Return the Tid of the current thread.
 */
Tid_t sys_ThreadSelf()
{
	return (Tid_t) cur_thread()->ptcb;
}


/**
  @brief Join the given thread.
  */
int sys_ThreadJoin(Tid_t tid, int* exitval)
{
  TCB* caller_thread = cur_thread(); // the called thread 
  PTCB* caller_ptcb = caller_thread->ptcb; // the called thread ptcb 
  PTCB* called_ptcb= (PTCB*) tid; // The thread to join

  if(called_ptcb == NULL){
    return -1;
  }

  // if the thread to join to is not in the same process or does not exist
  if(rlist_find(&(CURPROC->ptcb_list), called_ptcb, NULL) == NULL){
    //fprintf(stderr, "There is no thread with the given tid in this process.");
    //printf("Target Thread ID to Join: %p\n", tid);
    return -1;
  }

  // if the caller thread tried to join itself
  if(caller_ptcb == called_ptcb){
    //fprintf(stderr, "The given tid corresponds to the current thread.");
    return -1;
  }

  // if the thread to join to is detached
  if(called_ptcb->detached == 1){
    //fprintf(stderr, "The tid corresponds to a detached thread.");
    return -1;
  }

  // update the refcount as a thread waits to join this one
  called_ptcb->refcount++;

   /*sleep until the other thread exits or becomes detached
   use while loop in case there is a false wake up call */ 
  while(called_ptcb->detached == 0 && called_ptcb->exited == 0){
    kernel_wait(&called_ptcb->exit_cv, SCHED_USER); 
  }

  // the current thread was awoken (this might take some time)
  //decrease the refcount we have one less waiting thread
  called_ptcb->refcount--;

  // if the other thread became detached join has failed so return -1
  if(called_ptcb->detached == 1){
    //fprintf(stderr, "Thread to join became detached so ThreadJoin has failed.");
    return -1;
  }
  // store the exit value of the joined thread 
  if(exitval != NULL)
    *exitval = called_ptcb->exitval;
  
  if(called_ptcb->refcount == 0){
    // rlnode remove ptcb from CURPROC list
    rlist_remove(&called_ptcb->ptcb_list_node);
    free(called_ptcb); // called thread exited so we free the ptcb
  }
  return 0;
}

/**
  @brief Detach the given thread.
  */
int sys_ThreadDetach(Tid_t tid)
{
  PTCB* thread_to_detach = (PTCB*) tid; // the thread to detach

  // if the given tid is null return 
  if(thread_to_detach == NULL){
    return -1;
  }

  // if there is no thread with the given tid in this process
  if(rlist_find(&(CURPROC->ptcb_list), thread_to_detach, NULL) == NULL){
    return -1;
  }

  // if the thread to detach is exited 
  if(thread_to_detach->exited == 1){ 
    return -1;
  }
	
  // make the thread detached
  thread_to_detach->detached = 1;

  // wake up all the waiting threads because the thread became detached
  kernel_broadcast(&thread_to_detach->exit_cv);

  // all went well so return 0
  return 0;
}


/**
  @brief Terminate the current thread.
  */
void sys_ThreadExit(int exitval)
{

    TCB* curr_thread = cur_thread();//thread to exit.
    PTCB* curr_ptcb = curr_thread->ptcb; // ptcb of current thread.
    curr_ptcb->exitval = exitval;//store the exit value.
    curr_ptcb->exited = 1; //thread finished.

    PCB *curproc = CURPROC;  /* cache for efficiency */
    curproc->thread_count--;

    if(curr_ptcb->refcount > 0)//if there are threads who joined this one wake them up
      kernel_broadcast(&(curr_ptcb->exit_cv));




    if(curproc->thread_count==0){
     if(get_pid(curproc) != 1){


       /* Reparent any children of the exiting process to the 
       initial task */
      PCB* initpcb = get_pcb(1);
      while(!is_rlist_empty(& curproc->children_list)) {
        rlnode* child = rlist_pop_front(& curproc->children_list);
        child->pcb->parent = initpcb;
        rlist_push_front(& initpcb->children_list, child);
      }

      /* Add exited children to the initial task's exited list 
       and signal the initial task */
      if(!is_rlist_empty(& curproc->exited_list)) {
        rlist_append(& initpcb->exited_list, &curproc->exited_list);
        kernel_broadcast(& initpcb->child_exit);
      }

        /* Put me into my parent's exited list */
        rlist_push_front(& curproc->parent->exited_list, &curproc->exited_node);
        kernel_broadcast(& curproc->parent->child_exit);
      }


      assert(is_rlist_empty(& curproc->children_list));
      assert(is_rlist_empty(& curproc->exited_list));

      // Removing the ptcbs from the ptcb list since there are no more threads in the process
      while(!is_rlist_empty(&curproc->ptcb_list)){
        rlnode** ptr = (rlnode**) rlist_pop_front(&curproc->ptcb_list);
        free(*ptr);
      }



      /* 
      Do all the other cleanup we want here, close files etc. 
      */

      /* Release the args data */
      if(curproc->args) {
      free(curproc->args);
      curproc->args = NULL;   
      }

      /* Clean up FIDT */
      for(int i=0;i<MAX_FILEID;i++) {
        if(curproc->FIDT[i] != NULL) {
          FCB_decref(curproc->FIDT[i]);
          curproc->FIDT[i] = NULL;
        }
      }

      //rlnode is empty and remove ------here

      /* Disconnect my main_thread */
      curproc->main_thread = NULL;

      /* Now, mark the process as exited. */
      curproc->pstate = ZOMBIE;
  }
  /* Bye-bye cruel world */
  kernel_sleep(EXITED, SCHED_USER);

}

