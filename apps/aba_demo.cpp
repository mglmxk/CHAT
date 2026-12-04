#include <atomic>
#include <cstdint>
#include <iostream>

struct Node { int value; Node* next; };

struct Tagged { Node* ptr; std::uint64_t tag; };

int main() {
    Node* c = new Node{3, nullptr};
    Node* b = new Node{2, c};
    Node* a = new Node{1, b};

    std::cout << "=== Проблема ABA (голый указатель) ===\n";
    {
        std::atomic<Node*> head{a};   

        Node* expected = head.load();
        Node* desired_next = expected->next;
        std::cout << "T1: прочитал head=" << expected->value
                  << ", next=" << desired_next->value << " (засыпает)\n";

        head.store(b);         
        head.store(c);          
        a->next = c;            
        head.store(a);          
        std::cout << "T2: pop A, pop B, push A. head снова=" << head.load()->value
                  << ", но A->next теперь=" << a->next->value << "\n";

        bool ok = head.compare_exchange_strong(expected, desired_next);
        std::cout << "T1: CAS(head, A, B) = " << (ok ? "УСПЕХ" : "провал") << "\n";
        std::cout << "ABA: CAS прошёл, хотя структура изменилась. head="
                  << head.load()->value << " — вернули уже извлечённый B!\n\n";
    }

    std::cout << "=== Защита: счётчик версий (tagged pointer) ===\n";
    {
        a->next = b;  
        std::atomic<Tagged> head{Tagged{a, 0}};
        std::cout << "atomic<Tagged> lock-free: " << (head.is_lock_free() ? "да" : "нет") << "\n";

        Tagged expected = head.load();
        Node* desired_next = expected.ptr->next;
        std::cout << "T1: прочитал {" << expected.ptr->value << ", tag=" << expected.tag << "}\n";

        head.store(Tagged{b, 1});
        head.store(Tagged{c, 2});
        a->next = c;
        head.store(Tagged{a, 3});
        std::cout << "T2: pop A, pop B, push A. head={" << head.load().ptr->value
                  << ", tag=" << head.load().tag << "}\n";

        bool ok = head.compare_exchange_strong(expected, Tagged{desired_next, expected.tag + 1});
        std::cout << "T1: CAS = " << (ok ? "успех" : "ПРОВАЛ (версия не совпала)") << "\n";
        std::cout << "ABA предотвращён: указатель совпал, но версия изменилась — CAS отклонён.\n\n";
    }

    std::cout << "=== Почему безопасное освобождение памяти — отдельная задача ===\n";
    std::cout << "Счётчик версий решает ABA, но НЕ решает use-after-free: T1 всё ещё\n"
              << "разыменовывает expected.ptr->next, а узел мог быть освобождён T2.\n"
              << "В проде нужны hazard pointers / epoch-based reclamation / RCU.\n"
              << "Без них — падение или порча памяти. В нашем TreiberStack узлы не\n"
              << "освобождаются во время работы (чистим в деструкторе), поэтому ABA\n"
              << "и use-after-free исключены ценой удержания памяти.\n";

    delete a; delete b; delete c;
    return 0;
}