# Overview
A high performant, cross platform multiple-producer-single-consumer queue. This is what the MAIN use case is, but the use case for the data-structure can be much more than just a simple Mpsc-queue. The design of the structure makes it possible to use the data-structure as a single producer queue as well. 

The data-structure can be thought of as a Organized container for data needed to be processed. The idea of the design was to give freedom to the user (you). Even the choice on which algorithm to use when the data-structure is used as a Mpsc-queue has been left in the hands of the user.

So as you can see, the implementation is meant to be effective but yet remain flexible. 

# Features 
So the main feature was the fact of how flexible but yet ease of use this design provided. To give a more visual picture of how it's intended to be used a visual presentation is given below. 


- Picture

The data-structure also allows for index accessing (which should be done carefully), and it's implemented so that you don't need to think about where the token is placed to access the correct index. Just treat the index accessing as you would with any other array, just be aware of the fact that the very last slot in said token is not used. 

And the reason for that is the fact that the queue is implemented using a power of two, this is to gain performance (not using modulo). 

# Usage 
You might wonder, well how do I go about using this magical structure? It's very, very simple. I'll lay it out in a fool proof 2 step process then some code examples below. 

STEP'S
  1. Decide the size (must be power of two!!) and also the amount of threads (which then divides the container by that amount).
  2. Create a token to access said block, the token must be used to pop, push, get the size and almost any other function.

# Examples
Code examples
  
# Prerequisits
Now if you have gotten this far you might think, wow, this sounds to good to be true! Which is in fact the case :(. Jokes aside, to use this data-structure you need C++ 23 and above. 

# Installation 
- CMAKE way 

- Other way
