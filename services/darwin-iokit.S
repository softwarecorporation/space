.section .provider,"a",@progbits
header:
    .ascii "SPDYLIB1"
    .long 0, 3
    .long available - header, IODataQueueDataAvailable - header
    .long peek - header, IODataQueuePeek - header
    .long dequeue - header, IODataQueueDequeue - header
available:
    .asciz "_IODataQueueDataAvailable"
peek:
    .asciz "_IODataQueuePeek"
dequeue:
    .asciz "_IODataQueueDequeue"
.section .note.GNU-stack,"",@progbits
