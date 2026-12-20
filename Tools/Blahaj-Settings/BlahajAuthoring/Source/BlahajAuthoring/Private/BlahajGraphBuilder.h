#pragma once

// Small helper for generating Blueprint graphs from code. Every failure is recorded in
// Errors instead of asserting, so the authoring run can report exactly what went wrong.

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_Self.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"

struct FBlahajGraph
{
    UBlueprint* Blueprint = nullptr;
    UEdGraph* Graph = nullptr;
    TArray<FString>* Errors = nullptr;
    int32 X = 0;
    int32 Y = 0;
    UEdGraphPin* Cur = nullptr;      // current exec output
    UEdGraphPin* SelfPin = nullptr;

    FBlahajGraph(UBlueprint* InBlueprint, UEdGraph* InGraph, TArray<FString>& InErrors)
        : Blueprint(InBlueprint), Graph(InGraph), Errors(&InErrors) {}

    const UEdGraphSchema_K2* K2() const { return GetDefault<UEdGraphSchema_K2>(); }

    void Fail(const FString& Message) { Errors->Add(Message); }

    void Column(int32 InX, int32 InY) { X = InX; Y = InY; }

    template <typename T>
    T* New()
    {
        T* Node = NewObject<T>(Graph);
        Graph->AddNode(Node, false, false);
        Node->CreateNewGuid();
        Node->PostPlacedNewNode();
        Node->NodePosX = X;
        Node->NodePosY = Y;
        X += 340;
        return Node;
    }

    UEdGraphPin* Pin(UEdGraphNode* Node, FName Name, EEdGraphPinDirection Direction)
    {
        if (!Node)
        {
            Fail(FString::Printf(TEXT("Missing node while looking for pin %s"), *Name.ToString()));
            return nullptr;
        }
        for (UEdGraphPin* P : Node->Pins)
        {
            if (P->Direction == Direction && P->PinName == Name)
            {
                return P;
            }
        }
        FString Available;
        for (UEdGraphPin* P : Node->Pins)
        {
            Available += P->PinName.ToString() + (P->Direction == EGPD_Input ? TEXT("(in) ") : TEXT("(out) "));
        }
        Fail(FString::Printf(TEXT("Pin %s not found on %s. Pins: %s"), *Name.ToString(),
            *Node->GetNodeTitle(ENodeTitleType::ListView).ToString(), *Available));
        return nullptr;
    }

    UEdGraphPin* In(UEdGraphNode* Node, FName Name) { return Pin(Node, Name, EGPD_Input); }
    UEdGraphPin* ExecIn(UEdGraphNode* Node) { return Pin(Node, UEdGraphSchema_K2::PN_Execute, EGPD_Input); }
    UEdGraphPin* ThenOut(UEdGraphNode* Node) { return Pin(Node, UEdGraphSchema_K2::PN_Then, EGPD_Output); }
    UEdGraphPin* ElseOut(UEdGraphNode* Node) { return Pin(Node, UEdGraphSchema_K2::PN_Else, EGPD_Output); }
    void Mark(const TCHAR* Step) { UE_LOG(LogTemp, Display, TEXT("[BlahajAuthoring] %s"), Step); }
    UEdGraphPin* Out(UEdGraphNode* Node, FName Name = UEdGraphSchema_K2::PN_ReturnValue) { return Pin(Node, Name, EGPD_Output); }

    bool Link(UEdGraphPin* A, UEdGraphPin* B)
    {
        if (!A || !B)
        {
            Fail(TEXT("Tried to link a missing pin."));
            return false;
        }
        UEdGraphPin* Source = A->Direction == EGPD_Output ? A : B;
        UEdGraphPin* Target = A->Direction == EGPD_Output ? B : A;
        if (!K2()->TryCreateConnection(Source, Target))
        {
            Fail(FString::Printf(TEXT("Cannot connect %s.%s -> %s.%s"),
                *Source->GetOwningNode()->GetNodeTitle(ENodeTitleType::ListView).ToString(), *Source->PinName.ToString(),
                *Target->GetOwningNode()->GetNodeTitle(ENodeTitleType::ListView).ToString(), *Target->PinName.ToString()));
            return false;
        }
        return true;
    }

    void Lit(UEdGraphNode* Node, FName Name, const FString& Value)
    {
        if (UEdGraphPin* P = In(Node, Name))
        {
            K2()->TrySetDefaultValue(*P, Value);
        }
    }

    void LitObj(UEdGraphNode* Node, FName Name, UObject* Value)
    {
        if (UEdGraphPin* P = In(Node, Name))
        {
            K2()->TrySetDefaultObject(*P, Value);
            if (P->DefaultObject != Value)
            {
                Fail(FString::Printf(TEXT("Could not set object literal on %s"), *Name.ToString()));
            }
        }
    }

    void LitText(UEdGraphNode* Node, FName Name, const FString& Value)
    {
        if (UEdGraphPin* P = In(Node, Name))
        {
            K2()->TrySetDefaultText(*P, FText::FromString(Value));
        }
    }

    static FString Color(const FLinearColor& C)
    {
        return FString::Printf(TEXT("(R=%f,G=%f,B=%f,A=%f)"), C.R, C.G, C.B, C.A);
    }

    UEdGraphPin* Self()
    {
        if (!SelfPin)
        {
            const int32 SavedX = X, SavedY = Y;
            X = -400; Y = -400;
            UK2Node_Self* Node = New<UK2Node_Self>();
            Node->AllocateDefaultPins();
            SelfPin = Out(Node, UEdGraphSchema_K2::PN_Self);
            X = SavedX; Y = SavedY;
        }
        return SelfPin;
    }

    // Connects the world context pin (hidden on actors and widgets) to self.
    void Context(UEdGraphNode* Node)
    {
        for (const TCHAR* Name : { TEXT("WorldContextObject"), TEXT("__WorldContext") })
        {
            for (UEdGraphPin* P : Node->Pins)
            {
                if (P->Direction == EGPD_Input && P->PinName == Name && P->LinkedTo.Num() == 0)
                {
                    Link(Self(), P);
                }
            }
        }
    }

    // Appends an impure node to the current exec chain. Pure nodes are left alone.
    void Step(UEdGraphNode* Node)
    {
        UEdGraphPin* Exec = Node ? Node->FindPin(UEdGraphSchema_K2::PN_Execute, EGPD_Input) : nullptr;
        if (!Exec)
        {
            return;
        }
        if (Cur)
        {
            Link(Cur, Exec);
        }
        Cur = Node->FindPin(UEdGraphSchema_K2::PN_Then, EGPD_Output);
    }

    UK2Node_CallFunction* Call(UClass* Class, FName Function, bool bChain = true)
    {
        UFunction* Fn = Class ? Class->FindFunctionByName(Function) : nullptr;
        if (!Fn)
        {
            Fail(FString::Printf(TEXT("Function %s not found on %s"), *Function.ToString(),
                Class ? *Class->GetName() : TEXT("null")));
            return nullptr;
        }
        UK2Node_CallFunction* Node = New<UK2Node_CallFunction>();
        Node->SetFromFunction(Fn);
        Node->AllocateDefaultPins();
        Context(Node);
        if (bChain)
        {
            Step(Node);
        }
        return Node;
    }

    // Calls a function or custom event that lives on this Blueprint (requires a prior compile).
    UK2Node_CallFunction* CallSelf(FName Function, bool bChain = true)
    {
        UK2Node_CallFunction* Node = New<UK2Node_CallFunction>();
        Node->FunctionReference.SetSelfMember(Function);
        Node->AllocateDefaultPins();
        if (!Node->GetTargetFunction())
        {
            Fail(FString::Printf(TEXT("Self function %s does not exist yet"), *Function.ToString()));
        }
        if (bChain)
        {
            Step(Node);
        }
        return Node;
    }

    UEdGraphPin* Get(FName Variable)
    {
        UK2Node_VariableGet* Node = New<UK2Node_VariableGet>();
        Node->VariableReference.SetSelfMember(Variable);
        Node->AllocateDefaultPins();
        return Out(Node, Variable);
    }

    UEdGraphPin* GetFrom(UClass* Owner, FName Variable, UEdGraphPin* Target)
    {
        UK2Node_VariableGet* Node = New<UK2Node_VariableGet>();
        Node->VariableReference.SetExternalMember(Variable, Owner);
        Node->AllocateDefaultPins();
        Link(Target, In(Node, UEdGraphSchema_K2::PN_Self));
        return Out(Node, Variable);
    }

    UK2Node_VariableSet* Set(FName Variable, UEdGraphPin* Value)
    {
        UK2Node_VariableSet* Node = New<UK2Node_VariableSet>();
        Node->VariableReference.SetSelfMember(Variable);
        Node->AllocateDefaultPins();
        Step(Node);
        if (Value)
        {
            Link(Value, In(Node, Variable));
        }
        return Node;
    }

    UK2Node_VariableSet* SetLit(FName Variable, const FString& Literal)
    {
        UK2Node_VariableSet* Node = Set(Variable, nullptr);
        Lit(Node, Variable, Literal);
        return Node;
    }

    UK2Node_VariableSet* SetOn(UClass* Owner, FName Variable, UEdGraphPin* Target, UEdGraphPin* Value)
    {
        UK2Node_VariableSet* Node = New<UK2Node_VariableSet>();
        Node->VariableReference.SetExternalMember(Variable, Owner);
        Node->AllocateDefaultPins();
        Step(Node);
        Link(Target, In(Node, UEdGraphSchema_K2::PN_Self));
        Link(Value, In(Node, Variable));
        return Node;
    }

    UK2Node_VariableSet* SetOnLit(UClass* Owner, FName Variable, UEdGraphPin* Target, const FString& Literal)
    {
        UK2Node_VariableSet* Node = New<UK2Node_VariableSet>();
        Node->VariableReference.SetExternalMember(Variable, Owner);
        Node->AllocateDefaultPins();
        Step(Node);
        Link(Target, In(Node, UEdGraphSchema_K2::PN_Self));
        Lit(Node, Variable, Literal);
        return Node;
    }

    UK2Node_IfThenElse* Branch(UEdGraphPin* Condition)
    {
        UK2Node_IfThenElse* Node = New<UK2Node_IfThenElse>();
        Node->AllocateDefaultPins();
        if (Cur)
        {
            Link(Cur, ExecIn(Node));
        }
        Link(Condition, In(Node, UEdGraphSchema_K2::PN_Condition));
        Cur = nullptr;
        return Node;
    }

    UK2Node_DynamicCast* Cast(UClass* Target, UEdGraphPin* Object)
    {
        UK2Node_DynamicCast* Node = New<UK2Node_DynamicCast>();
        Node->TargetType = Target;
        Node->AllocateDefaultPins();
        Step(Node);
        Link(Object, Node->GetCastSourcePin());
        return Node;
    }

    UK2Node_Event* Override(UClass* Owner, FName EventName)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            auto* Event = ::Cast<UK2Node_Event>(Node);
            if (Event && Event->EventReference.GetMemberName() == EventName)
            {
                // Turn the editor's gray starter node into a normal one.
                Event->SetEnabledState(ENodeEnabledState::Enabled);
                Event->NodeComment.Empty();
                Event->bCommentBubbleVisible = false;
                return Event;
            }
        }
        UK2Node_Event* Event = New<UK2Node_Event>();
        Event->EventReference.SetExternalMember(EventName, Owner);
        Event->bOverrideFunction = true;
        Event->AllocateDefaultPins();
        return Event;
    }

    UK2Node_CustomEvent* Custom(FName Name, const TArray<TPair<FName, FEdGraphPinType>>& Params = {})
    {
        UK2Node_CustomEvent* Node = New<UK2Node_CustomEvent>();
        Node->CustomFunctionName = Name;
        Node->AllocateDefaultPins();
        for (const auto& Param : Params)
        {
            Node->CreateUserDefinedPin(Param.Key, Param.Value, EGPD_Output);
        }
        return Node;
    }

    // Starts an exec chain at an event or exec pin.
    void Begin(UEdGraphNode* Event, int32 InX, int32 InY)
    {
        Column(InX, InY);
        Cur = Event ? Event->FindPin(UEdGraphSchema_K2::PN_Then, EGPD_Output) : nullptr;
        if (!Cur && Event)
        {
            for (UEdGraphPin* P : Event->Pins)
            {
                if (P->Direction == EGPD_Output && P->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
                {
                    Cur = P;
                    break;
                }
            }
        }
    }
};

inline FEdGraphPinType BlahajPin(FName Category, UObject* SubObject = nullptr, FName SubCategory = NAME_None)
{
    FEdGraphPinType Type;
    Type.PinCategory = Category;
    Type.PinSubCategory = SubCategory;
    Type.PinSubCategoryObject = SubObject;
    return Type;
}
